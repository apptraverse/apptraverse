#include "google_oauth.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <wincred.h>
#include <winhttp.h>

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

constexpr std::string_view kLegacyCalendarScope =
    "https://www.googleapis.com/auth/calendar.events.owned.readonly";
constexpr std::string_view kCalendarEventsScope =
    "https://www.googleapis.com/auth/calendar.events.readonly";
constexpr std::string_view kCalendarScopes =
    "https://www.googleapis.com/auth/calendar.events.readonly "
    "https://www.googleapis.com/auth/calendar.calendarlist.readonly";
constexpr std::string_view kCallbackPath = "/oauth2callback";
constexpr std::size_t kMaxResponseBytes = 4 * 1024 * 1024;

class HttpHandle {
 public:
  explicit HttpHandle(HINTERNET handle) : handle_{handle} {}
  ~HttpHandle() {
    if (handle_) WinHttpCloseHandle(handle_);
  }
  HttpHandle(HttpHandle const&) = delete;
  HttpHandle& operator=(HttpHandle const&) = delete;
  HINTERNET get() const { return handle_; }

 private:
  HINTERNET handle_;
};

class SocketHandle {
 public:
  explicit SocketHandle(SOCKET handle) : handle_{handle} {}
  ~SocketHandle() { Close(); }
  SocketHandle(SocketHandle const&) = delete;
  SocketHandle& operator=(SocketHandle const&) = delete;
  SOCKET get() const { return handle_; }
  void Close() {
    if (handle_ != INVALID_SOCKET) closesocket(std::exchange(handle_, INVALID_SOCKET));
  }

 private:
  SOCKET handle_;
};

class Winsock {
 public:
  Winsock() {
    WSADATA info{};
    active_ = WSAStartup(MAKEWORD(2, 2), &info) == 0;
  }
  ~Winsock() {
    if (active_) WSACleanup();
  }
  Winsock(Winsock const&) = delete;
  Winsock& operator=(Winsock const&) = delete;
  bool active() const { return active_; }

 private:
  bool active_{};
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

std::wstring WidenAscii(std::string_view value) {
  return std::wstring{value.begin(), value.end()};
}

bool VisibleAscii(std::string_view value) {
  return !value.empty() && std::ranges::all_of(value, [](char c) {
    return c >= '!' && c <= '~';
  });
}

bool ValidClientId(std::string_view value) {
  return !value.empty() && value.size() <= 255 && std::ranges::all_of(value, Unreserved);
}

GoogleHttpResult Request(wchar_t const* host, wchar_t const* method,
                         wchar_t const* path, std::wstring_view headers,
                         std::string_view body, std::stop_token stop) {
  if (stop.stop_requested()) return {};
  HINTERNET session_handle = WinHttpOpen(L"AppTraverse Calendar/1",
      WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
      WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session_handle && GetLastError() == ERROR_INVALID_PARAMETER) {
    session_handle = WinHttpOpen(L"AppTraverse Calendar/1",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
  }
  HttpHandle session{session_handle};
  if (!session.get() || !WinHttpSetTimeouts(session.get(), 4000, 4000, 4000, 4000)) {
    return {};
  }
  HttpHandle connection{WinHttpConnect(session.get(), host, INTERNET_DEFAULT_HTTPS_PORT, 0)};
  if (!connection.get()) return {};
  HttpHandle request{WinHttpOpenRequest(connection.get(), method, path,
      nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
  if (!request.get()) return {};
  DWORD redirect_policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY,
                        &redirect_policy, sizeof(redirect_policy))) {
    return {};
  }
  if (stop.stop_requested() ||
      !WinHttpSendRequest(request.get(), headers.data(), static_cast<DWORD>(headers.size()),
          body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data()),
          static_cast<DWORD>(body.size()), static_cast<DWORD>(body.size()), 0) ||
      stop.stop_requested() || !WinHttpReceiveResponse(request.get(), nullptr)) {
    return {};
  }

  DWORD status{};
  DWORD status_length = sizeof(status);
  if (!WinHttpQueryHeaders(request.get(),
          WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
          WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_length, WINHTTP_NO_HEADER_INDEX)) {
    return {};
  }
  std::string response;
  std::array<char, 8192> chunk{};
  while (!stop.stop_requested()) {
    DWORD count{};
    if (!WinHttpReadData(request.get(), chunk.data(), static_cast<DWORD>(chunk.size()), &count)) {
      return {};
    }
    if (count == 0) return {status, std::move(response)};
    if (response.size() + count > kMaxResponseBytes) return {};
    response.append(chunk.data(), count);
  }
  return {};
}

GoogleHttpResult PostToken(wchar_t const* path, std::string_view body, std::stop_token stop) {
  return Request(L"oauth2.googleapis.com", L"POST", path,
                 L"Content-Type: application/x-www-form-urlencoded\r\n", body, stop);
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
  if (!BCRYPT_SUCCESS(BCryptGenRandom(nullptr, bytes.data(),
                                     static_cast<ULONG>(bytes.size()),
                                     BCRYPT_USE_SYSTEM_PREFERRED_RNG))) {
    return {};
  }
  return Base64Url(bytes);
}

std::string MakeChallenge(std::string& verifier) {
  BCRYPT_ALG_HANDLE algorithm{};
  if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(
          &algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0))) {
    return {};
  }

  DWORD object_size{};
  DWORD size_written{};
  std::string result;
  if (BCRYPT_SUCCESS(BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH,
          reinterpret_cast<unsigned char*>(&object_size), sizeof(object_size),
          &size_written, 0)) && size_written == sizeof(object_size)) {
    std::vector<unsigned char> object(object_size);
    BCRYPT_HASH_HANDLE hash{};
    if (BCRYPT_SUCCESS(BCryptCreateHash(algorithm, &hash, object.data(),
            object_size, nullptr, 0, 0))) {
      std::array<unsigned char, 32> digest{};
      if (BCRYPT_SUCCESS(BCryptHashData(hash,
              reinterpret_cast<unsigned char*>(verifier.data()),
              static_cast<ULONG>(verifier.size()), 0)) &&
          BCRYPT_SUCCESS(BCryptFinishHash(hash, digest.data(),
              static_cast<ULONG>(digest.size()), 0))) {
        result = Base64Url(digest);
      }
      BCryptDestroyHash(hash);
    }
  }
  BCryptCloseAlgorithmProvider(algorithm, 0);
  return result;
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

bool Readable(SOCKET socket) {
  fd_set reading;
  FD_ZERO(&reading);
  FD_SET(socket, &reading);
  timeval wait{0, 100000};
  return select(0, &reading, nullptr, nullptr, &wait) > 0;
}

unsigned short ListenOnLoopback(SOCKET socket) {
  sockaddr_in endpoint{};
  endpoint.sin_family = AF_INET;
  endpoint.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int endpoint_size = sizeof(endpoint);
  BOOL exclusive = TRUE;
  u_long nonblocking = 1;
  if (setsockopt(socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                 reinterpret_cast<char const*>(&exclusive), sizeof(exclusive)) != 0 ||
      bind(socket, reinterpret_cast<sockaddr*>(&endpoint), sizeof(endpoint)) != 0 ||
      listen(socket, SOMAXCONN) != 0 ||
      ioctlsocket(socket, FIONBIO, &nonblocking) != 0 ||
      getsockname(socket, reinterpret_cast<sockaddr*>(&endpoint), &endpoint_size) != 0) {
    return 0;
  }
  return ntohs(endpoint.sin_port);
}

std::string ReadCallback(SOCKET socket, Clock::time_point deadline, std::stop_token stop) {
  std::string request;
  std::array<char, 2048> chunk{};
  while (!stop.stop_requested() && Clock::now() < deadline) {
    if (!Readable(socket)) continue;
    int const count = recv(socket, chunk.data(), static_cast<int>(chunk.size()), 0);
    if (count == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) continue;
    if (count <= 0) return {};
    request.append(chunk.data(), static_cast<std::size_t>(count));
    if (request.size() > 16384) return {};
    if (request.find("\r\n\r\n") != std::string::npos) return request;
  }
  return {};
}

void ReplyToBrowser(SOCKET socket, bool accepted) {
  std::string_view const message =
      accepted ? "Return to AppTraverse Calendar. You can close this tab."
               : "This request does not match an active AppTraverse Calendar connection.";
  std::string response = accepted ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 400 Bad Request\r\n";
  response += "Content-Type: text/plain; charset=utf-8\r\n"
              "Cache-Control: no-store\r\n"
              "Referrer-Policy: no-referrer\r\n"
              "Connection: close\r\nContent-Length: ";
  response += std::to_string(message.size());
  response += "\r\n\r\n";
  response += message;
  DWORD const limit = 200;
  if (setsockopt(socket, SOL_SOCKET, SO_SNDTIMEO,
                 reinterpret_cast<char const*>(&limit), sizeof(limit)) != 0) {
    return;
  }
  send(socket, response.data(), static_cast<int>(response.size()), 0);
}

Callback WaitForCallback(SOCKET listener, std::string_view state, std::stop_token stop) {
  auto const deadline = Clock::now() + 3min;
  while (!stop.stop_requested() && Clock::now() < deadline) {
    if (!Readable(listener)) continue;
    SocketHandle peer{accept(listener, nullptr, nullptr)};
    if (peer.get() == INVALID_SOCKET) continue;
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

std::wstring CredentialName(std::string_view client_id) {
  return L"AppTraverse.Calendar.Google." + WidenAscii(client_id);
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

  Winsock winsock;
  if (!winsock.active()) return TokenError("Could not initialize the local OAuth listener.");
  SocketHandle listener{socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
  if (listener.get() == INVALID_SOCKET) return TokenError("Could not create the local OAuth listener.");
  auto const port = ListenOnLoopback(listener.get());
  if (port == 0) return TokenError("Could not start the local OAuth listener.");
  std::string redirect = "http://127.0.0.1:" + std::to_string(port);
  redirect += kCallbackPath;
  auto const url = WidenAscii("https://accounts.google.com/o/oauth2/v2/auth?" + Form({
      {"client_id", credentials.client_id}, {"redirect_uri", redirect},
      {"response_type", "code"}, {"scope", kCalendarScopes}, {"access_type", "offline"},
      {"prompt", "consent"}, {"code_challenge", challenge},
      {"code_challenge_method", "S256"}, {"state", state},
  }));
  if (stop.stop_requested()) return TokenError("Google Calendar request cancelled.");
  if (reinterpret_cast<INT_PTR>(ShellExecuteW(
          nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32) {
    return TokenError("Could not open the system browser for Google Calendar.");
  }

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
  return ReadToken(PostToken(L"/token", body, stop), true, stop);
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
  return ReadToken(PostToken(L"/token", body, stop), false, stop);
}

bool RevokeGoogle(std::string_view refresh_token, std::stop_token stop) {
  return VisibleAscii(refresh_token) &&
         PostToken(L"/revoke", Form({{"token", refresh_token}}), stop).status == 200;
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
  auto const path_storage = std::wstring{path};
  auto const header = L"Authorization: Bearer " + WidenAscii(access_token) + L"\r\n";
  return Request(L"www.googleapis.com", L"GET", path_storage.c_str(), header, {}, stop);
}

StoredGoogleRefreshToken LoadGoogleRefreshToken(std::string_view client_id) {
  if (!ValidClientId(client_id)) return {{}, true};
  auto const name = CredentialName(client_id);
  PCREDENTIALW data{};
  if (!CredReadW(name.c_str(), CRED_TYPE_GENERIC, 0, &data)) {
    return {{}, GetLastError() != ERROR_NOT_FOUND};
  }
  std::string token;
  if (data->CredentialBlobSize != 0) {
    token.assign(reinterpret_cast<char const*>(data->CredentialBlob), data->CredentialBlobSize);
  }
  CredFree(data);
  if (!VisibleAscii(token)) return {{}, true};
  return {std::move(token), false};
}

bool SaveGoogleRefreshToken(std::string_view client_id, std::string_view refresh_token) {
  if (!ValidClientId(client_id) || !VisibleAscii(refresh_token) ||
      refresh_token.size() > CRED_MAX_CREDENTIAL_BLOB_SIZE) {
    return false;
  }
  auto name = CredentialName(client_id);
  CREDENTIALW data{};
  data.Type = CRED_TYPE_GENERIC;
  data.TargetName = name.data();
  data.CredentialBlobSize = static_cast<DWORD>(refresh_token.size());
  data.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char*>(refresh_token.data()));
  data.Persist = CRED_PERSIST_LOCAL_MACHINE;
  return CredWriteW(&data, 0) != 0;
}

bool DeleteGoogleRefreshToken(std::string_view client_id) {
  if (!ValidClientId(client_id)) return false;
  auto const name = CredentialName(client_id);
  return CredDeleteW(name.c_str(), CRED_TYPE_GENERIC, 0) != 0 ||
         GetLastError() == ERROR_NOT_FOUND;
}

}  // namespace apptraverse::example::calendar
