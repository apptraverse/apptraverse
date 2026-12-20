#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <Security/Security.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <utility>

#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include "calendar_service.h"
#include "common/google_json.h"
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
#include <charconv>
#include <ctime>
#include <filesystem>
#include "tests/calendar_fixture_events.h"
#endif

// Objective-C entry points in CalendarGoogleTransport.swift.
@interface ATCalendarGoogleTransport : NSObject
+ (NSURLSessionDataTask*)taskForRequest:(NSURLRequest*)request
                            completion:(void (^)(NSData*, NSInteger))completion;
+ (NSString*)randomOAuthValue;
+ (NSString*)challengeForVerifier:(NSString*)verifier;
@end

namespace apptraverse::example::calendar {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
using Cancellation = std::shared_ptr<std::atomic_bool>;

constexpr auto kRefreshInterval = 5min;
constexpr auto kEventWindow = std::chrono::days{30};
constexpr std::string_view kCallbackPath = "/oauth2callback";
constexpr std::string_view kEventsScope =
    "https://www.googleapis.com/auth/calendar.events.readonly";
constexpr std::string_view kLegacyEventsScope =
    "https://www.googleapis.com/auth/calendar.events.owned.readonly";
constexpr std::string_view kCalendarScopes =
    "https://www.googleapis.com/auth/calendar.events.readonly "
    "https://www.googleapis.com/auth/calendar.calendarlist.readonly";

std::int64_t UnixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
}

std::string Environment(char const* key) {
  auto const* value = std::getenv(key);
  return value ? value : "";
}

NSString* NativeString(std::string_view value) {
  return [[NSString alloc] initWithBytes:value.data() length:value.size()
                               encoding:NSUTF8StringEncoding];
}

std::string String(NSString* value) {
  auto const* utf8 = value.UTF8String;
  return utf8 ? std::string{utf8, [value lengthOfBytesUsingEncoding:NSUTF8StringEncoding]}
              : std::string{};
}

bool Unreserved(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
}

bool VisibleAscii(std::string_view value) {
  return !value.empty() &&
      std::ranges::all_of(value, [](char c) { return c >= '!' && c <= '~'; });
}

bool ValidClientId(std::string_view value) {
  return !value.empty() && value.size() <= 255 && std::ranges::all_of(value, Unreserved);
}

using Parameter = std::pair<std::string_view, std::string_view>;

std::string Form(std::initializer_list<Parameter> fields) {
  constexpr char hex[] = "0123456789ABCDEF";
  std::string encoded;
  for (auto const& [name, value] : fields) {
    if (!encoded.empty()) encoded += '&';
    encoded += name;
    encoded += '=';
    for (unsigned char byte : value) {
      if (Unreserved(static_cast<char>(byte))) {
        encoded += static_cast<char>(byte);
      } else {
        encoded += '%';
        encoded += hex[byte >> 4];
        encoded += hex[byte & 15];
      }
    }
  }
  return encoded;
}

struct Credentials {
  std::string client_id;
  std::string client_secret;
};

// Only pass fixed operation names and numeric error codes. Request details can contain credentials.
void ReportFailure(char const* message) {
  std::fprintf(stderr, "Calendar: %s.\n", message);
}

void ReportFailure(char const* operation, char const* code_kind, long code) {
  std::fprintf(stderr, "Calendar: %s failed (%s %ld).\n", operation, code_kind, code);
}

NSDictionary* KeychainQuery(std::string_view client_id) {
  return @{
    (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
    (__bridge id)kSecAttrService: @"org.apptraverse.Calendar.Google",
    (__bridge id)kSecAttrAccount: NativeString(client_id),
  };
}

struct StoredToken {
  std::string value;
  bool failed{};
};

StoredToken LoadRefreshToken(std::string_view client_id) {
  NSMutableDictionary* query = [KeychainQuery(client_id) mutableCopy];
  query[(__bridge id)kSecReturnData] = @YES;
  query[(__bridge id)kSecMatchLimit] = (__bridge id)kSecMatchLimitOne;
  CFTypeRef result = nullptr;
  auto const status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
  id item = CFBridgingRelease(result);
  if (status == errSecItemNotFound) return {};
  if (status != errSecSuccess) {
    ReportFailure("reading the Google credential from Keychain", "OSStatus", status);
    return {{}, true};
  }
  NSData* data = [item isKindOfClass:[NSData class]] ? item : nil;
  if (data.length == 0 || data.length > 8192) {
    ReportFailure("Keychain returned an invalid Google credential payload");
    return {{}, true};
  }
  std::string value(static_cast<char const*>(data.bytes), data.length);
  if (!VisibleAscii(value)) {
    ReportFailure("Keychain returned an invalid Google credential payload");
    return {{}, true};
  }
  return {std::move(value), false};
}

bool SaveRefreshToken(std::string_view client_id, std::string_view token) {
  if (!VisibleAscii(token) || token.size() > 8192) {
    ReportFailure("Google returned an invalid refresh credential payload");
    return false;
  }
  NSDictionary* query = KeychainQuery(client_id);
  NSData* data = [NSData dataWithBytes:token.data() length:token.size()];
  NSDictionary* values = @{(__bridge id)kSecValueData: data};
  auto status = SecItemUpdate((__bridge CFDictionaryRef)query, (__bridge CFDictionaryRef)values);
  if (status == errSecItemNotFound) {
    NSMutableDictionary* item = [query mutableCopy];
    [item addEntriesFromDictionary:values];
    status = SecItemAdd((__bridge CFDictionaryRef)item, nullptr);
    if (status == errSecDuplicateItem) {
      status = SecItemUpdate((__bridge CFDictionaryRef)query, (__bridge CFDictionaryRef)values);
    }
  }
  if (status == errSecSuccess) return true;
  ReportFailure("saving the Google credential in Keychain", "OSStatus", status);
  return false;
}

bool DeleteRefreshToken(std::string_view client_id) {
  if (!ValidClientId(client_id)) return false;
  auto const status = SecItemDelete((__bridge CFDictionaryRef)KeychainQuery(client_id));
  if (status == errSecSuccess || status == errSecItemNotFound) return true;
  ReportFailure("deleting the Google credential from Keychain", "OSStatus", status);
  return false;
}

struct HttpResult {
  NSInteger status{};
  std::string body;
};

HttpResult Request(NSMutableURLRequest* request, Cancellation const& cancelled) {
  if (*cancelled) return {};
  if (!request) {
    ReportFailure("could not create the HTTPS request");
    return {};
  }
  auto const done = dispatch_semaphore_create(0);
  __block NSData* response = nil;
  __block NSInteger response_status = 0;
  NSURLSessionDataTask* task = [ATCalendarGoogleTransport
      taskForRequest:request completion:^(NSData* data, NSInteger status) {
        response = data;
        response_status = status;
        dispatch_semaphore_signal(done);
      }];
  [task resume];
  while (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC)) != 0) {
    if (*cancelled) {
      [task cancel];
      return {};
    }
  }
  if (*cancelled || response.length == 0) return {*cancelled ? 0 : response_status, {}};
  return {response_status, std::string(static_cast<char const*>(response.bytes), response.length)};
}

HttpResult PostToken(NSString* endpoint, std::string const& form, Cancellation const& cancelled) {
  auto* request = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:endpoint]];
  request.HTTPMethod = @"POST";
  [request setValue:@"application/x-www-form-urlencoded" forHTTPHeaderField:@"Content-Type"];
  request.HTTPBody = [NSData dataWithBytes:form.data() length:form.size()];
  return Request(request, cancelled);
}

bool ReadOnlyPath(std::string_view path) {
  if (!VisibleAscii(path) || path.find_first_of("#\\") != path.npos) return false;
  if (path.starts_with("/calendar/v3/users/me/calendarList?")) return true;
  constexpr std::string_view prefix = "/calendar/v3/calendars/";
  if (!path.starts_with(prefix)) return false;
  path.remove_prefix(prefix.size());
  auto const separator = path.find('/');
  if (separator == path.npos || !path.substr(separator).starts_with("/events?")) return false;
  auto id = path.substr(0, separator);
  if (id.empty() || id == "." || id == "..") return false;
  while (!id.empty()) {
    if (Unreserved(id.front())) {
      id.remove_prefix(1);
    } else if (id.starts_with("%40") || id.starts_with("%23") || id.starts_with("%2B")) {
      id.remove_prefix(3);
    } else {
      return false;
    }
  }
  return true;
}

HttpResult GetCalendar(std::string const& path, std::string_view access_token,
                       Cancellation const& cancelled) {
  if (!ReadOnlyPath(path) || !VisibleAscii(access_token)) {
    ReportFailure("could not construct a valid read-only Google Calendar request");
    return {};
  }
  auto* url = [NSURL URLWithString:NativeString("https://www.googleapis.com" + path)];
  if (!url) {
    ReportFailure("could not construct the Google Calendar URL");
    return {};
  }
  auto* request = [NSMutableURLRequest requestWithURL:url];
  [request setValue:[@"Bearer " stringByAppendingString:NativeString(access_token)]
   forHTTPHeaderField:@"Authorization"];
  return Request(request, cancelled);
}

class Socket {
 public:
  explicit Socket(int fd) : fd_{fd} {}
  ~Socket() { Close(); }
  Socket(Socket const&) = delete;
  Socket& operator=(Socket const&) = delete;
  int get() const { return fd_; }
  void Close() {
    if (fd_ >= 0) close(std::exchange(fd_, -1));
  }

 private:
  int fd_;
};

bool Nonblocking(int fd) {
  auto const flags = fcntl(fd, F_GETFL);
  return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0 &&
      fcntl(fd, F_SETFD, FD_CLOEXEC) == 0;
}

unsigned ListenOnLoopback(int fd) {
  sockaddr_in address{};
  address.sin_len = sizeof(address);
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  auto* generic_address = reinterpret_cast<sockaddr*>(&address);
  socklen_t length = sizeof(address);
  if (fd < 0 || !Nonblocking(fd) || bind(fd, generic_address, length) != 0 ||
      listen(fd, 4) != 0 || getsockname(fd, generic_address, &length) != 0) {
    ReportFailure("starting the OAuth loopback listener", "errno", errno);
    return 0;
  }
  return ntohs(address.sin_port);
}

bool WaitForSocket(int fd, short events, Clock::time_point deadline, Cancellation const& cancelled) {
  while (!*cancelled && Clock::now() < deadline) {
    pollfd descriptor{fd, events, 0};
    auto const ready = poll(&descriptor, 1, 100);
    if (ready > 0) return (descriptor.revents & events) != 0;
    if (ready < 0 && errno != EINTR) {
      ReportFailure("waiting on an OAuth loopback socket", "errno", errno);
      return false;
    }
  }
  return false;
}

std::string ReadRequest(int fd, Clock::time_point deadline, Cancellation const& cancelled) {
  std::string request;
  char buffer[1024];
  while (request.size() < 8192 && WaitForSocket(fd, POLLIN, deadline, cancelled)) {
    auto const length = recv(fd, buffer, sizeof(buffer), 0);
    if (length < 0 && (errno == EAGAIN || errno == EINTR)) continue;
    if (length <= 0) break;
    request.append(buffer, static_cast<std::size_t>(length));
    if (request.size() > 8192) return {};
    if (request.find("\r\n\r\n") != std::string::npos) return request;
  }
  return {};
}

struct Callback {
  std::string code;
  bool denied{};
};

Callback CheckCallback(std::string_view request, std::string_view state, unsigned port) {
  auto const end = request.find("\r\n");
  if (end == request.npos) return {};
  auto line = request.substr(0, end);
  if (!line.starts_with("GET ")) return {};
  line.remove_prefix(4);
  auto const separator = line.find(' ');
  if (separator == line.npos) return {};
  auto const target = line.substr(0, separator);
  if (!target.starts_with("/oauth2callback?")) return {};
  auto const origin = "http://127.0.0.1:" + std::to_string(port);
  auto* components = [NSURLComponents componentsWithString:
      NativeString(origin + std::string{target})];
  if (!components || String(components.path) != kCallbackPath || components.fragment) return {};
  NSString* returned_state = nil;
  NSString* code = nil;
  NSString* error = nil;
  for (NSURLQueryItem* item in components.queryItems) {
    if (!item.value) return {};
    if ([item.name isEqualToString:@"state"]) {
      if (returned_state) return {};
      returned_state = item.value;
    } else if ([item.name isEqualToString:@"code"]) {
      if (code) return {};
      code = item.value;
    } else if ([item.name isEqualToString:@"error"]) {
      if (error) return {};
      error = item.value;
    }
  }
  if (String(returned_state) != state || (code && error)) return {};
  if (error.length != 0) return {{}, true};
  auto authorization_code = String(code);
  if (!VisibleAscii(authorization_code) || authorization_code.size() > 4096) return {};
  return {std::move(authorization_code), false};
}

void Reply(int fd, std::string_view body, bool accepted, Cancellation const& cancelled) {
  auto const header = std::string{accepted ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 400 Bad Request\r\n"} +
      "Content-Type: text/plain; charset=utf-8\r\nCache-Control: no-store\r\n"
      "Connection: close\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n";
  auto const response = header + std::string{body};
  auto remaining = std::string_view{response};
  auto const deadline = Clock::now() + 500ms;
  while (!remaining.empty() && WaitForSocket(fd, POLLOUT, deadline, cancelled)) {
    auto const sent = send(fd, remaining.data(), remaining.size(), 0);
    if (sent < 0 && (errno == EAGAIN || errno == EINTR)) continue;
    if (sent <= 0) break;
    remaining.remove_prefix(static_cast<std::size_t>(sent));
  }
}

Callback WaitForCallback(int listener, std::string_view state, unsigned port,
                         Cancellation const& cancelled) {
  auto const deadline = Clock::now() + 2min;
  while (WaitForSocket(listener, POLLIN, deadline, cancelled)) {
    Socket connection{accept(listener, nullptr, nullptr)};
    if (connection.get() < 0) {
      if (errno == EINTR || errno == EWOULDBLOCK || errno == ECONNABORTED) continue;
      ReportFailure("accepting the OAuth loopback callback", "errno", errno);
      return {};
    }
    int const no_sigpipe = 1;
    if (!Nonblocking(connection.get()) ||
        setsockopt(connection.get(), SOL_SOCKET, SO_NOSIGPIPE, &no_sigpipe, sizeof(no_sigpipe)) != 0) {
      ReportFailure("configuring the OAuth loopback callback socket", "errno", errno);
      continue;
    }
    auto const request = ReadRequest(connection.get(), std::min(deadline, Clock::now() + 2s), cancelled);
    auto callback = CheckCallback(request, state, port);
    bool const accepted = callback.denied || !callback.code.empty();
    Reply(connection.get(), accepted ? "Return to the Calendar app." : "Invalid Calendar OAuth callback.",
          accepted, cancelled);
    if (accepted) return callback;
  }
  return {};
}

bool OpenBrowser(NSURL* url, Cancellation const& cancelled) {
  if (!url || *cancelled) return false;
  auto const cancellation = cancelled;
  auto const done = dispatch_semaphore_create(0);
  auto const deadline = Clock::now() + 30s;
  __block bool opened = false;
  dispatch_async(dispatch_get_main_queue(), ^{
    if (!*cancellation && Clock::now() < deadline)
      opened = [[NSWorkspace sharedWorkspace] openURL:url];
    dispatch_semaphore_signal(done);
  });
  while (!*cancelled && Clock::now() < deadline) {
    if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC)) == 0) {
      return opened;
    }
  }
  return false;
}

struct TokenResult {
  std::string access_token;
  std::string refresh_token;
  unsigned expires_in{};
  bool reconnect{};
};

bool HasEventsScope(std::string_view scopes) {
  while (!scopes.empty()) {
    auto const end = scopes.find(' ');
    auto const scope = scopes.substr(0, end);
    if (scope == kEventsScope || scope == kLegacyEventsScope) return true;
    if (end == scopes.npos) break;
    scopes.remove_prefix(end + 1);
  }
  return false;
}

TokenResult ReadToken(HttpResult const& result, bool initial) {
  if (result.status == 0) return {};
  GoogleTokenResponse token{};
  bool const parsed = ParseGoogleTokenResponse(result.body, token);
  if (result.status != 200) {
    ReportFailure("exchanging the Google OAuth token", "HTTP status", result.status);
    TokenResult error;
    error.reconnect = !initial && parsed && token.error == "invalid_grant";
    return error;
  }
  if (!parsed || !token.error.empty()) {
    ReportFailure("Google OAuth returned an invalid token response");
    return {};
  }
  if ((!token.scope.empty() && !HasEventsScope(token.scope)) ||
      !VisibleAscii(token.access_token) ||
      (initial && token.refresh_token.empty()) ||
      (!token.refresh_token.empty() && !VisibleAscii(token.refresh_token)) ||
      (token.token_type != "Bearer" && token.token_type != "bearer") ||
      token.expires_in <= 0 || token.expires_in > std::numeric_limits<unsigned>::max()) {
    ReportFailure("Google OAuth returned an unusable token or scope");
    return {};
  }
  return {std::move(token.access_token), std::move(token.refresh_token),
          static_cast<unsigned>(token.expires_in), false};
}

TokenResult ExchangeToken(Credentials const& credentials, std::string form, bool initial,
                          Cancellation const& cancelled) {
  if (!credentials.client_secret.empty()) form += '&' + Form({{"client_secret", credentials.client_secret}});
  return ReadToken(PostToken(@"https://oauth2.googleapis.com/token", form, cancelled), initial);
}

TokenResult Authorize(Credentials const& credentials, Cancellation const& cancelled) {
  if (!ValidClientId(credentials.client_id) || *cancelled) return {};
  auto const state = String([ATCalendarGoogleTransport randomOAuthValue]);
  NSString* native_verifier = [ATCalendarGoogleTransport randomOAuthValue];
  if (!native_verifier || state.empty()) return {};
  auto const verifier = String(native_verifier);
  auto const challenge = String([ATCalendarGoogleTransport challengeForVerifier:native_verifier]);
  if (challenge.empty()) {
    ReportFailure("could not prepare the Google OAuth challenge");
    return {};
  }
  Socket listener{socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
  auto const port = ListenOnLoopback(listener.get());
  if (port == 0) return {};
  auto const redirect = "http://127.0.0.1:" + std::to_string(port) + std::string{kCallbackPath};
  auto const browser_url = "https://accounts.google.com/o/oauth2/v2/auth?" +
      Form({{"client_id", credentials.client_id}, {"redirect_uri", redirect},
            {"response_type", "code"}, {"scope", kCalendarScopes}, {"access_type", "offline"},
            {"prompt", "consent"}, {"code_challenge", challenge},
            {"code_challenge_method", "S256"}, {"state", state}});
  if (!OpenBrowser([NSURL URLWithString:NativeString(browser_url)], cancelled)) {
    if (!*cancelled) ReportFailure("the system browser could not open the Google OAuth request");
    return {};
  }
  auto const callback = WaitForCallback(listener.get(), state, port, cancelled);
  listener.Close();
  if (*cancelled) return {};
  if (callback.code.empty()) {
    ReportFailure(callback.denied ? "Google OAuth was declined" :
                                    "no valid Google OAuth loopback callback was received");
    return {};
  }
  return ExchangeToken(credentials, Form({
      {"client_id", credentials.client_id}, {"code", callback.code},
      {"code_verifier", verifier}, {"grant_type", "authorization_code"},
      {"redirect_uri", redirect},
  }), true, cancelled);
}

TokenResult Refresh(Credentials const& credentials, std::string_view refresh_token,
                    Cancellation const& cancelled) {
  if (!ValidClientId(credentials.client_id) || !VisibleAscii(refresh_token)) return {};
  return ExchangeToken(credentials, Form({
      {"client_id", credentials.client_id}, {"refresh_token", refresh_token},
      {"grant_type", "refresh_token"},
  }), false, cancelled);
}

struct EventsResult {
  NSInteger status{};
  bool primary_only{};
  std::vector<CalendarEvent> events;
};

template <class Page, class Path, class Parse, class Collect>
NSInteger ReadPages(std::string_view access_token, Cancellation const& cancelled,
                    Path path_for, Parse parse, Collect collect) {
  std::set<std::string> page_tokens;
  std::string page_token;
  do {
    if (*cancelled) return 0;
    auto const response = GetCalendar(path_for(page_token), access_token, cancelled);
    if (response.status != 200) return response.status;
    Page page;
    if (!parse(response.body, page)) {
      ReportFailure("Google Calendar returned an invalid list or events page");
      return 0;
    }
    collect(page);
    page_token = std::move(page.next_page_token);
    if (!page_token.empty() && !page_tokens.insert(page_token).second) {
      ReportFailure("Google Calendar repeated a pagination cursor");
      return 0;
    }
  } while (!page_token.empty());
  return 200;
}

EventsResult FetchEvents(std::string_view access_token, Cancellation const& cancelled) {
  std::set<std::string> calendars;
  auto const list_status = ReadPages<GoogleCalendarListPage>(
      access_token, cancelled, GoogleCalendarListPath, ParseGoogleCalendarListPage,
      [&](GoogleCalendarListPage& page) {
        calendars.insert(std::make_move_iterator(page.selected_ids.begin()),
                         std::make_move_iterator(page.selected_ids.end()));
      });
  if (list_status == 403) {
    calendars = {"primary"};
  } else if (list_status != 200) {
    return {list_status, false, {}};
  }

  EventsResult result{200, list_status == 403, {}};
  auto const begin = UnixNow();
  auto const end = begin + std::chrono::seconds{kEventWindow}.count();
  for (auto const& calendar : calendars) {
    auto const offset = result.events.size();
    auto const status = ReadPages<GoogleCalendarPage>(access_token, cancelled,
        [&](std::string_view token) { return GoogleCalendarEventsPath(begin, end, token, calendar); },
        ParseGoogleCalendarPage, [&](GoogleCalendarPage& page) {
          for (auto& event : page.events) {
            event.id = calendar + "\n" + event.id;
            result.events.push_back(std::move(event));
          }
        });
    if (!result.primary_only && (status == 404 || status == 410)) {
      result.events.resize(offset);
      continue;
    }
    if (status != 200) return {status, false, {}};
  }
  std::stable_sort(result.events.begin(), result.events.end(), [](auto const& a, auto const& b) {
    return a.start_unix_seconds < b.start_unix_seconds;
  });
  return result;
}

#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
bool FixtureOffline() {
  auto const path = Environment("APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE");
  if (path.empty()) return false;
  std::error_code error;
  return std::filesystem::exists(path, error) || static_cast<bool>(error);
}

std::vector<CalendarEvent> FixtureEvents(bool recovered) {
  auto const now = UnixNow();
  auto const wall_clock = static_cast<std::time_t>(now);
  std::tm local{};
  localtime_r(&wall_clock, &local);
  auto const local_date = std::chrono::year{local.tm_year + 1900} /
      std::chrono::month{static_cast<unsigned>(local.tm_mon + 1)} /
      std::chrono::day{static_cast<unsigned>(local.tm_mday)};
  auto const midnight = std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::sys_days{local_date}.time_since_epoch()).count();
  constexpr auto day = std::chrono::seconds{std::chrono::days{1}}.count();
  std::vector<CalendarEvent> events{
      {"focus-day", recovered ? "Focus day after reconnect" : "Focus day",
       {}, midnight, midnight + 2 * day, true},
      // Keep the long meeting upcoming throughout the Debug acceptance steps.
      {"team-sync", kLongFixtureTitle, {}, now + 600, now + 2400, false},
      {"design-review", "Design review", {}, now + 7200, now + 9000, false}};
  for (std::size_t i = events.size(); i < kFixtureEventCount; ++i) {
    auto const start = now + static_cast<std::int64_t>(i) * 7200;
    auto const serial = std::to_string(i - 2);
    events.push_back({"session-" + serial, "Session " + serial, {}, start, start + 1800, false});
  }
  return events;
}

std::vector<CalendarEvent> FixtureSameLabelEvents(bool reordered) {
  auto const timestamp = Environment("APPTRAVERSE_CALENDAR_FIXTURE_REORDER_TIMESTAMP");
  auto const* end = timestamp.data() + timestamp.size();
  std::int64_t run_start{};
  auto const parsed = std::from_chars(timestamp.data(), end, run_start);
  if (parsed.ec != std::errc{} || parsed.ptr != end || run_start <= 0) {
    std::fputs("Calendar reorder fixture requires a shared UNIX timestamp\n", stderr);
    std::abort();
  }

  std::vector<CalendarEvent> events;
  events.reserve(kFixtureEventCount);
  for (std::size_t index = 0; index < kFixtureEventCount; ++index) {
    // The anchor and the preceding meeting are identical except for their IDs.
    auto const minute = static_cast<std::int64_t>(index == 4 ? 3 : index);
    auto const start = run_start + 1800 + 60 * minute;
    events.push_back({"same-label-" + std::to_string(index), "Parallel meeting",
                      {}, start, start + 1800, false});
  }
  if (reordered) std::swap(events[3].id, events[4].id);
  return events;
}
#endif

}  // namespace

class CalendarService::Impl {
 public:
  explicit Impl(std::function<void(CalendarSnapshot)> publish)
      : publish_{std::move(publish)},
        credentials_{Environment("APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_ID"),
                     Environment("APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_SECRET")},
        worker_{[this] { Run(); }} {}

  ~Impl() {
    {
      std::lock_guard lock{mutex_};
      ending_ = true;
      *active_ = true;
    }
    wake_.notify_one();
    worker_.join();
#ifndef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    @autoreleasepool {
      // Finish queued local logout when exiting before the worker could handle it.
      if (std::ranges::find(commands_, CalendarCommand::Disconnect) != commands_.end() &&
          !DeleteLocalGrant()) {
        std::fputs("Calendar: local credential deletion failed during shutdown.\n", stderr);
      }
    }
#endif
  }

  void Submit(CalendarCommand command) {
    {
      std::lock_guard lock{mutex_};
      if (command == CalendarCommand::Disconnect) {
        *active_ = true;
        commands_.clear();
      }
      commands_.push_back(command);
    }
    wake_.notify_one();
  }

 private:
  void Run() {
    @autoreleasepool {
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
      ReadCalendar(active_);
#else
      if (credentials_.client_id.empty()) {
        Publish(CalendarStatus::Unconfigured);
      } else if (!ValidClientId(credentials_.client_id)) {
        ReportFailure("the Google OAuth client ID in the environment is invalid");
        Publish(CalendarStatus::AuthorizationFailed);
      } else {
        auto stored = LoadRefreshToken(credentials_.client_id);
        refresh_token_ = std::move(stored.value);
        if (stored.failed) Publish(CalendarStatus::AuthorizationFailed);
        else Publish(refresh_token_.empty() ? CalendarStatus::Disconnected : CalendarStatus::Connecting);
      }
#endif
    }
    auto next_refresh = Clock::now();
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    // In cold recovery only the native Refresh button may fetch during the test.
    if (Environment("APPTRAVERSE_MAC_CALENDAR_TEST_PHASE") == "reorder")
      next_refresh += kRefreshInterval;
#endif
    for (;;) {
      auto command = CalendarCommand::Refresh;
      Cancellation operation;
      {
        std::unique_lock lock{mutex_};
        auto has_command = [this] { return ending_ || !commands_.empty(); };
        if (Connected()) wake_.wait_until(lock, next_refresh, has_command);
        else wake_.wait(lock, has_command);
        if (ending_) return;
        if (!commands_.empty()) {
          command = commands_.front();
          commands_.pop_front();
        }
        operation = active_ = std::make_shared<std::atomic_bool>(false);
      }
      @autoreleasepool {
        switch (command) {
          case CalendarCommand::Connect: Connect(operation); break;
          case CalendarCommand::Refresh: ReadCalendar(operation); break;
          case CalendarCommand::Disconnect: Disconnect(operation); break;
        }
      }
      next_refresh = Clock::now() + kRefreshInterval;
    }
  }

  bool Connected() const {
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    return fixture_connected_;
#else
    return !refresh_token_.empty();
#endif
  }

  void Connect(Cancellation const& cancelled) {
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    fixture_connected_ = true;
    snapshot_.events.clear();
    Publish(CalendarStatus::Connecting, true);
    ReadCalendar(cancelled);
#else
    if (!ValidClientId(credentials_.client_id)) {
      ReportFailure("the Google OAuth client ID in the environment is missing or invalid");
      Publish(credentials_.client_id.empty() ? CalendarStatus::Unconfigured :
                                               CalendarStatus::AuthorizationFailed);
      return;
    }
    bool const upgrading = snapshot_.status == CalendarStatus::PrimaryReady;
    if (Connected() && !upgrading) {
      ReadCalendar(cancelled);
      return;
    }
    if (!Connected()) {
      snapshot_.events.clear();
      Publish(CalendarStatus::Connecting, true);
    } else {
      Publish(CalendarStatus::Connecting);
    }
    auto token = Authorize(credentials_, cancelled);
    if (*cancelled) return;
    if (token.access_token.empty() || token.refresh_token.empty()) {
      Publish(upgrading ? CalendarStatus::PrimaryReady : CalendarStatus::AuthorizationFailed);
      return;
    }
    if (UseToken(std::move(token))) {
      snapshot_.events.clear();
      Publish(CalendarStatus::Connecting, true);
      ReadCalendar(cancelled);
    }
#endif
  }

  bool DeleteLocalGrant() const {
    return credentials_.client_id.empty() || DeleteRefreshToken(credentials_.client_id);
  }

  void Disconnect(Cancellation const& cancelled) {
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    fixture_connected_ = false;
    snapshot_.events.clear();
    Publish(CalendarStatus::Disconnected, true);
#else
    auto revoked_token = std::exchange(refresh_token_, {});
    access_token_.clear();
    snapshot_.events.clear();
    if (!DeleteLocalGrant()) {
      Publish(CalendarStatus::Offline, true);
      return;
    }
    Publish(CalendarStatus::Disconnected, true);
    if (!revoked_token.empty() && !*cancelled &&
        PostToken(@"https://oauth2.googleapis.com/revoke", Form({{"token", revoked_token}}), cancelled).status != 200) {
      std::fputs("Calendar: Google revocation did not complete after local disconnect.\n", stderr);
    }
#endif
  }

  void ReadCalendar(Cancellation const& cancelled) {
    if (!Connected() || *cancelled) return;
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    if (FixtureOffline()) {
      Publish(CalendarStatus::Offline);
      return;
    }
    if (snapshot_.status != CalendarStatus::Ready) {
      auto const phase = Environment("APPTRAVERSE_MAC_CALENDAR_TEST_PHASE");
      if (phase == "reorder-seed" || phase == "reorder")
        snapshot_.events = FixtureSameLabelEvents(phase == "reorder");
      else
        snapshot_.events = FixtureEvents(snapshot_.status == CalendarStatus::Offline);
    }
    Publish(CalendarStatus::Ready);
#else
    if ((access_token_.empty() || Clock::now() >= access_expires_) && !RefreshAccess(cancelled)) return;
    auto result = FetchEvents(access_token_, cancelled);
    if (result.status == 401 && !*cancelled) {
      if (!RefreshAccess(cancelled)) return;
      result = FetchEvents(access_token_, cancelled);
    }
    if (*cancelled) return;
    if (result.status == 200) {
      snapshot_.events = std::move(result.events);
      Publish(result.primary_only ? CalendarStatus::PrimaryReady : CalendarStatus::Ready);
    } else if (result.status == 401) {
      ReportFailure("reading Google Calendar after refreshing authorization", "HTTP status", result.status);
      RequireReconnect();
    } else {
      if (result.status != 0) ReportFailure("reading Google Calendar", "HTTP status", result.status);
      Publish(CalendarStatus::Offline);
    }
#endif
  }

  bool RefreshAccess(Cancellation const& cancelled) {
    auto result = Refresh(credentials_, refresh_token_, cancelled);
    if (*cancelled) return false;
    if (result.reconnect) {
      RequireReconnect();
      return false;
    }
    if (result.access_token.empty()) {
      Publish(CalendarStatus::Offline);
      return false;
    }
    return UseToken(std::move(result));
  }

  bool UseToken(TokenResult token) {
    if (!token.refresh_token.empty() && token.refresh_token != refresh_token_) {
      if (!SaveRefreshToken(credentials_.client_id, token.refresh_token)) {
        Publish(Connected() ? CalendarStatus::Offline : CalendarStatus::AuthorizationFailed);
        return false;
      }
      refresh_token_ = std::move(token.refresh_token);
    }
    access_token_ = std::move(token.access_token);
    auto const lifetime = std::chrono::seconds{token.expires_in};
    access_expires_ = Clock::now() + lifetime - std::min(lifetime / 2, 30s);
    return true;
  }

  void RequireReconnect() {
    refresh_token_.clear();
    access_token_.clear();
    snapshot_.events.clear();
    if (!DeleteLocalGrant()) {
      std::fputs("Calendar: could not remove the expired local credential.\n", stderr);
    }
    Publish(CalendarStatus::Reconnect);
  }

  void Publish(CalendarStatus status, bool clear_user_state = false) {
    snapshot_.status = status;
    snapshot_.clear_user_state = clear_user_state;
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    snapshot_.cache_owner = "calendar-fixture-client";
#else
    snapshot_.cache_owner = credentials_.client_id;
#endif
    publish_(snapshot_);
  }

  std::function<void(CalendarSnapshot)> publish_;
  Credentials const credentials_;
  CalendarSnapshot snapshot_{CalendarStatus::Unconfigured, {}};
  std::string refresh_token_;
  std::string access_token_;
  Clock::time_point access_expires_{};
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
  bool fixture_connected_{true};
#endif
  std::mutex mutex_;
  std::condition_variable wake_;
  std::deque<CalendarCommand> commands_;
  Cancellation active_{std::make_shared<std::atomic_bool>(false)};
  bool ending_{};
  std::thread worker_;
};

CalendarService::CalendarService(std::function<void(CalendarSnapshot)> publish)
    : impl_{std::make_unique<Impl>(std::move(publish))} {}

CalendarService::~CalendarService() = default;

void CalendarService::Submit(CalendarCommand command) {
  impl_->Submit(command);
}

}  // namespace apptraverse::example::calendar
