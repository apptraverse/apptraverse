#include "../windows/google_oauth.h"
#include <curl/curl.h>
#include <libsecret/secret.h>
#include <gio/gio.h>
#include <sys/socket.h>
#include <sys/random.h>
#include <netinet/in.h>
#include <poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#include <algorithm>
#include <array>
#include <chrono>
#include <initializer_list>
#include <limits>
#include <span>
#include <utility>
#include <vector>
#include "common/google_json.h"

namespace apptraverse::example::calendar {
namespace {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
constexpr std::string_view kLegacyCalendarScope = "https://www.googleapis.com/auth/calendar.events.owned.readonly";
constexpr std::string_view kCalendarEventsScope = "https://www.googleapis.com/auth/calendar.events.readonly";
constexpr std::string_view kCalendarScopes = "https://www.googleapis.com/auth/calendar.events.readonly https://www.googleapis.com/auth/calendar.calendarlist.readonly";
constexpr std::string_view kCallbackPath = "/oauth2callback";
constexpr std::size_t kMaxResponseBytes = 4 * 1024 * 1024;
class SocketHandle {
 public:
  explicit SocketHandle(int socket) : socket_{socket} {}
  ~SocketHandle() { Close(); }
  SocketHandle(SocketHandle const&) = delete;
  SocketHandle& operator=(SocketHandle const&) = delete;
  int get() const { return socket_; }
  void Close() { if (socket_ >= 0) close(std::exchange(socket_, -1)); }
 private:
  int socket_;
};
bool Unreserved(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
}

std::string Encode(std::string_view value) {
  constexpr char kHex[] = "0123456789ABCDEF";
  std::string result;
  for (unsigned char c : value) {
    if (Unreserved(static_cast<char>(c))) {
      result.push_back(static_cast<char>(c));
    } else {
      result.push_back('%');
      result.push_back(kHex[c >> 4]);
      result.push_back(kHex[c & 15]);
    }
  }
  return result;
}

using Parameter = std::pair<std::string_view, std::string_view>;

std::string Form(std::initializer_list<Parameter> parameters) {
  std::string result;
  for (auto const& [key, value] : parameters) {
    if (!result.empty()) result += '&';
    result.append(key);
    result += '=';
    result += Encode(value);
  }
  return result;
}

bool VisibleAscii(std::string_view value) {
  return !value.empty() && std::ranges::all_of(value, [](char c) {
    return c >= '!' && c <= '~';
  });
}

bool ValidClientId(std::string_view value) {
  return !value.empty() && value.size() <= 255 && std::ranges::all_of(value, Unreserved);
}

struct CurlGlobal {
  bool ready = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
  ~CurlGlobal() { if (ready) curl_global_cleanup(); }
};
struct CurlResponse { std::string body; std::stop_token stop; };
std::size_t AppendResponse(char* data, std::size_t size, std::size_t count, void* opaque) {
  auto& response = *static_cast<CurlResponse*>(opaque);
  if (response.stop.stop_requested() || size > kMaxResponseBytes || count > kMaxResponseBytes / std::max<std::size_t>(size, 1)) return 0;
  auto const bytes = size * count;
  if (response.body.size() > kMaxResponseBytes - bytes) return 0;
  response.body.append(data, bytes);
  return bytes;
}
int RequestProgress(void* opaque, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
  return static_cast<CurlResponse*>(opaque)->stop.stop_requested() ? 1 : 0;
}
GoogleHttpResult Request(char const* host, char const* method, char const* path,
                         std::string_view header, std::string_view body, std::stop_token stop) {
  static CurlGlobal global;
  if (!global.ready || stop.stop_requested()) return {};
  auto* curl = curl_easy_init();
  if (!curl) return {};
  struct Cleanup {
    CURL* curl; curl_slist* headers{};
    ~Cleanup() { curl_slist_free_all(headers); curl_easy_cleanup(curl); }
  } cleanup{curl};
  std::string const url = std::string{"https://"} + host + path;
  std::string const header_storage{header};
  if (!header.empty()) {
    cleanup.headers = curl_slist_append(nullptr, header_storage.c_str());
    if (!cleanup.headers) return {};
  }
  CurlResponse response{{}, stop};
  bool const configured =
      curl_easy_setopt(curl, CURLOPT_URL, url.c_str()) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cleanup.headers) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 4000L) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 16000L) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, AppendResponse) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, RequestProgress) == CURLE_OK &&
      curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &response) == CURLE_OK;
  if (!configured) return {};
  if (!body.empty() && (curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.data()) != CURLE_OK ||
      curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(body.size())) != CURLE_OK)) return {};
  if (curl_easy_perform(curl) != CURLE_OK || stop.stop_requested()) return {};
  long status{};
  if (curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status) != CURLE_OK || status < 0) return {};
  return {static_cast<unsigned>(status), std::move(response.body)};
}
GoogleHttpResult PostToken(char const* path, std::string_view body, std::stop_token stop) {
  return Request("oauth2.googleapis.com", "POST", path, "Content-Type: application/x-www-form-urlencoded", body, stop);
}
std::string Base64Url(std::span<unsigned char const> bytes) {
  constexpr char kAlphabet[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  std::string result;
  unsigned bits = 0;
  unsigned buffer = 0;
  for (auto byte : bytes) {
    buffer = (buffer << 8) | byte;
    bits += 8;
    while (bits >= 6) {
      bits -= 6;
      result.push_back(kAlphabet[(buffer >> bits) & 63]);
    }
  }
  if (bits != 0) result.push_back(kAlphabet[(buffer << (6 - bits)) & 63]);
  return result;
}

std::string RandomKey() {
  std::array<unsigned char, 32> bytes{};
  std::size_t offset = 0;
  while (offset < bytes.size()) {
    auto const count = getrandom(bytes.data() + offset, bytes.size() - offset, 0);
    if (count < 0 && errno == EINTR) continue;
    if (count <= 0) return {};
    offset += static_cast<std::size_t>(count);
  }
  return Base64Url(bytes);
}
std::string MakeChallenge(std::string const& verifier) {
  auto* checksum = g_checksum_new(G_CHECKSUM_SHA256);
  if (!checksum) return {};
  g_checksum_update(checksum, reinterpret_cast<guchar const*>(verifier.data()), verifier.size());
  std::array<unsigned char, 32> digest{};
  gsize length = digest.size();
  g_checksum_get_digest(checksum, digest.data(), &length);
  g_checksum_free(checksum);
  return length == digest.size() ? Base64Url(digest) : std::string{};
}
int HexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool Decode(std::string_view encoded, std::string& result) {
  for (std::size_t i = 0; i < encoded.size(); ++i) {
    char c = encoded[i];
    if (c == '%') {
      if (i + 2 >= encoded.size()) return false;
      int const high = HexDigit(encoded[i + 1]);
      int const low = HexDigit(encoded[i + 2]);
      if (high < 0 || low < 0) return false;
      c = static_cast<char>((high << 4) | low);
      i += 2;
    } else if (c == '+') {
      c = ' ';
    }
    if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) return false;
    result.push_back(c);
  }
  return true;
}

struct Callback {
  std::string code;
  bool denied{};
};

Callback ParseCallback(std::string_view request, std::string_view expected_state) {
  auto const end = request.find("\r\n");
  if (end == std::string_view::npos) return {};
  auto first_line = request.substr(0, end);
  if (!first_line.starts_with("GET ") || !first_line.ends_with(" HTTP/1.1")) return {};
  first_line.remove_prefix(4);
  first_line.remove_suffix(9);
  auto const question = first_line.find('?');
  if (question == std::string_view::npos || first_line.substr(0, question) != kCallbackPath) {
    return {};
  }
  auto query = first_line.substr(question + 1);
  std::string code;
  std::string state;
  std::string error;
  while (!query.empty()) {
    auto const separator = query.find('&');
    auto const field = query.substr(0, separator);
    auto const equals = field.find('=');
    if (equals == std::string_view::npos) return {};
    std::string key;
    if (!Decode(field.substr(0, equals), key)) return {};
    std::string* value = nullptr;
    if (key == "code") value = &code;
    if (key == "state") value = &state;
    if (key == "error") value = &error;
    if (value && (!value->empty() || !Decode(field.substr(equals + 1), *value) ||
                  !VisibleAscii(*value))) {
      return {};
    }
    query = separator == std::string_view::npos ? std::string_view{}
                                               : query.substr(separator + 1);
  }
  if (state != expected_state || code.empty() == error.empty()) return {};
  return {std::move(code), !error.empty()};
}

bool Readable(int socket) {
  pollfd descriptor{socket, POLLIN, 0};
  return poll(&descriptor, 1, 100) > 0 && (descriptor.revents & POLLIN);
}
unsigned short ListenOnLoopback(int socket) {
  sockaddr_in endpoint{};
  endpoint.sin_family = AF_INET;
  endpoint.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  socklen_t size = sizeof(endpoint);
  if (bind(socket, reinterpret_cast<sockaddr*>(&endpoint), sizeof(endpoint)) != 0 ||
      listen(socket, SOMAXCONN) != 0 || fcntl(socket, F_SETFL, O_NONBLOCK) != 0 ||
      getsockname(socket, reinterpret_cast<sockaddr*>(&endpoint), &size) != 0) return 0;
  return ntohs(endpoint.sin_port);
}
std::string ReadCallback(int socket, Clock::time_point deadline, std::stop_token stop) {
  std::string request;
  std::array<char, 2048> chunk{};
  while (!stop.stop_requested() && Clock::now() < deadline) {
    if (!Readable(socket)) continue;
    auto const count = recv(socket, chunk.data(), chunk.size(), MSG_DONTWAIT);
    if (count < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) continue;
    if (count <= 0) return {};
    request.append(chunk.data(), static_cast<std::size_t>(count));
    if (request.size() > 16384) return {};
    if (request.find("\r\n\r\n") != std::string::npos) return request;
  }
  return {};
}
void ReplyToBrowser(int socket, bool accepted) {
  std::string_view const message = accepted ? "Return to AppTraverse Calendar. You can close this tab."
      : "This request does not match an active AppTraverse Calendar connection.";
  std::string response = accepted ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 400 Bad Request\r\n";
  response += "Content-Type: text/plain; charset=utf-8\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\nContent-Length: ";
  response += std::to_string(message.size()) + "\r\n\r\n";
  response += message;
  send(socket, response.data(), response.size(), MSG_NOSIGNAL | MSG_DONTWAIT);
}
Callback WaitForCallback(int listener, std::string_view state, std::stop_token stop) {
  auto const deadline = Clock::now() + 3min;
  while (!stop.stop_requested() && Clock::now() < deadline) {
    if (!Readable(listener)) continue;
    SocketHandle peer{accept4(listener, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK)};
    if (peer.get() < 0) continue;
    auto const request = ReadCallback(peer.get(), std::min(deadline, Clock::now() + 1s), stop);
    if (stop.stop_requested()) return {};
    auto response = ParseCallback(request, state);
    bool const valid = response.denied || !response.code.empty();
    ReplyToBrowser(peer.get(), valid);
    if (valid) return response;
  }
  return {};
}
GoogleTokenResult TokenError(std::string error, bool reconnect = false) {
  return {{}, {}, 0, reconnect, std::move(error)};
}

bool HasCalendarScope(std::string_view scopes) {
  while (!scopes.empty()) {
    auto const end = scopes.find(' ');
    auto const scope = scopes.substr(0, end);
    if (scope == kCalendarEventsScope || scope == kLegacyCalendarScope) return true;
    if (end == std::string_view::npos) break;
    scopes.remove_prefix(end + 1);
  }
  return false;
}

GoogleTokenResult ReadToken(GoogleHttpResult response, bool initial, std::stop_token stop) {
  if (stop.stop_requested()) return TokenError("Google Calendar request cancelled.");
  if (response.status == 0) return TokenError("Could not reach Google Calendar.");
  GoogleTokenResponse token{};
  if (!ParseGoogleTokenResponse(response.body, token)) {
    return TokenError("Google returned an invalid token response.");
  }
  if (response.status != 200 || !token.error.empty()) {
    if (!initial && token.error == "invalid_grant") {
      return TokenError("Google Calendar access expired. Connect again.", true);
    }
    return TokenError("Google rejected the Calendar connection. Check the desktop OAuth configuration.");
  }
  if ((!token.scope.empty() && !HasCalendarScope(token.scope)) ||
      !VisibleAscii(token.access_token) ||
      (initial && token.refresh_token.empty()) ||
      (!token.refresh_token.empty() && !VisibleAscii(token.refresh_token)) ||
      (token.token_type != "Bearer" && token.token_type != "bearer") ||
      token.expires_in <= 0 || token.expires_in > (std::numeric_limits<unsigned>::max)()) {
    return TokenError("Google did not grant usable Calendar access.");
  }
  return {std::move(token.access_token), std::move(token.refresh_token),
          static_cast<unsigned>(token.expires_in), false, {}};
}


std::string AuthorizationUrl(std::string_view client, std::string_view redirect,
                             std::string_view challenge, std::string_view state) {
  return "https://accounts.google.com/o/oauth2/v2/auth?" + Form({
      {"client_id", client}, {"redirect_uri", redirect},
      {"response_type", "code"}, {"scope", kCalendarScopes}, {"access_type", "offline"},
      {"prompt", "consent"}, {"code_challenge", challenge},
      {"code_challenge_method", "S256"}, {"state", state},
  });
}

}  // namespace
GoogleTokenResult AuthorizeGoogle(GoogleCredentials const& credentials, std::stop_token stop) {
  if (!ValidClientId(credentials.client_id)) {
    return TokenError("Configure a Google Desktop OAuth client before connecting.");
  }
  if (stop.stop_requested()) return TokenError("Google Calendar request cancelled.");

  auto const state = RandomKey();
  auto verifier = RandomKey();
  auto const challenge = verifier.empty() ? std::string{} : MakeChallenge(verifier);
  if (state.empty() || challenge.empty()) return TokenError("Could not initialize Google OAuth.");

  SocketHandle listener{socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, IPPROTO_TCP)};
  if (listener.get() < 0) return TokenError("Could not create the local OAuth listener.");
  auto const port = ListenOnLoopback(listener.get());
  if (port == 0) return TokenError("Could not start the local OAuth listener.");
  std::string redirect = "http://127.0.0.1:" + std::to_string(port);
  redirect += kCallbackPath;
  auto const url = AuthorizationUrl(credentials.client_id, redirect, challenge, state);
  if (stop.stop_requested()) return TokenError("Google Calendar request cancelled.");
  GError* error = nullptr;
  bool const opened = g_app_info_launch_default_for_uri(url.c_str(), nullptr, &error);
  if (error) g_error_free(error);
  if (!opened) return TokenError("Could not open the system browser for Google Calendar.");
  auto const callback = WaitForCallback(listener.get(), state, stop);
  listener.Close();
  if (stop.stop_requested()) return TokenError("Google Calendar request cancelled.");
  if (callback.denied) return TokenError("Google Calendar access was not granted.");
  if (callback.code.empty()) return TokenError("Google Calendar authorization timed out.");

  auto body = Form({{"client_id", credentials.client_id}, {"code", callback.code},
                    {"code_verifier", verifier}, {"grant_type", "authorization_code"},
                    {"redirect_uri", redirect}});
  if (!credentials.client_secret.empty()) {
    body += '&' + Form({{"client_secret", credentials.client_secret}});
  }
  return ReadToken(PostToken("/token", body, stop), true, stop);
}

GoogleTokenResult RefreshGoogle(GoogleCredentials const& credentials, std::string_view refresh_token,
                               std::stop_token stop) {
  if (!ValidClientId(credentials.client_id) || !VisibleAscii(refresh_token)) {
    return TokenError("Connect Google Calendar again.", true);
  }
  auto body = Form({{"client_id", credentials.client_id}, {"refresh_token", refresh_token},
                    {"grant_type", "refresh_token"}});
  if (!credentials.client_secret.empty()) {
    body += '&' + Form({{"client_secret", credentials.client_secret}});
  }
  return ReadToken(PostToken("/token", body, stop), false, stop);
}

bool RevokeGoogle(std::string_view refresh_token, std::stop_token stop) {
  return VisibleAscii(refresh_token) &&
         PostToken("/revoke", Form({{"token", refresh_token}}), stop).status == 200;
}

bool IsCalendarReadPath(std::wstring_view path) {
  if (path.starts_with(L"/calendar/v3/users/me/calendarList?")) return true;
  constexpr std::wstring_view root = L"/calendar/v3/calendars/";
  if (!path.starts_with(root)) return false;
  path.remove_prefix(root.size());
  auto const end = path.find(L'/');
  if (end == path.npos || !path.substr(end).starts_with(L"/events?")) return false;
  auto id = path.substr(0, end);
  if (id.empty() || id == L"." || id == L"..") return false;
  for (std::size_t i = 0; i < id.size(); ++i) {
    if (id[i] >= L'!' && id[i] <= L'~' && Unreserved(static_cast<char>(id[i]))) continue;
    auto const escaped = id.substr(i, 3);
    if (escaped != L"%40" && escaped != L"%23" && escaped != L"%2B") return false;
    i += 2;
  }
  return true;
}

GoogleHttpResult GetGoogleCalendar(std::wstring_view path, std::string_view access_token,
                                  std::stop_token stop) {
  if (!IsCalendarReadPath(path) ||
      !std::ranges::all_of(path, [](wchar_t c) { return c >= L'!' && c <= L'~' && c != L'#'; }) ||
      !VisibleAscii(access_token)) {
    return {};
  }
  auto const path_storage = std::string{path.begin(), path.end()};
  auto const header = "Authorization: Bearer " + std::string{access_token};
  return Request("www.googleapis.com", "GET", path_storage.c_str(), header, {}, stop);
}
namespace {
SecretSchema const kCredentialSchema = [] {
  SecretSchema schema{};
  schema.name = "org.apptraverse.Calendar.Google";
  schema.flags = SECRET_SCHEMA_NONE;
  schema.attributes[0] = {"client-id", SECRET_SCHEMA_ATTRIBUTE_STRING};
  return schema;
}();
}
StoredGoogleRefreshToken LoadGoogleRefreshToken(std::string_view client_id) {
  if (!ValidClientId(client_id)) return {{}, true};
  std::string const owner{client_id};
  GError* error = nullptr;
  gchar* value = secret_password_lookup_sync(&kCredentialSchema, nullptr, &error,
                                              "client-id", owner.c_str(), nullptr);
  if (error) { g_error_free(error); if (value) secret_password_free(value); return {{}, true}; }
  if (!value) return {};
  std::string token{value};
  secret_password_free(value);
  if (!VisibleAscii(token)) return {{}, true};
  return {std::move(token), false};
}
bool SaveGoogleRefreshToken(std::string_view client_id, std::string_view refresh_token) {
  if (!ValidClientId(client_id) || !VisibleAscii(refresh_token) || refresh_token.size() > 16384) return false;
  std::string const owner{client_id}, value{refresh_token};
  GError* error = nullptr;
  bool const saved = secret_password_store_sync(&kCredentialSchema, SECRET_COLLECTION_DEFAULT,
      "AppTraverse Google Calendar", value.c_str(), nullptr, &error, "client-id", owner.c_str(), nullptr);
  if (error) g_error_free(error);
  return saved;
}
bool DeleteGoogleRefreshToken(std::string_view client_id) {
  if (!ValidClientId(client_id)) return false;
  std::string const owner{client_id};
  GError* error = nullptr;
  secret_password_clear_sync(&kCredentialSchema, nullptr, &error, "client-id", owner.c_str(), nullptr);
  bool const success = error == nullptr;
  if (error) g_error_free(error);
  return success;
}
}  // namespace apptraverse::example::calendar
