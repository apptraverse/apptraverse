#include "login.h"
#include "room.h"
#include "apptraverse/application_profile.h"
#include "google_json.h"

#include <windows.h>
#include <winhttp.h>

namespace guest_counter {
namespace {
using Json = apptraverse::example::calendar::GoogleJsonValue;

bool Read(std::string_view text, Json& object, std::size_t fields) {
  return text.size() <= 4096 && apptraverse::example::calendar::ParseGoogleJson(text, object) &&
         object.kind == Json::Kind::kObject && object.object.size() == fields;
}

std::string String(Json const& object, std::string_view key) {
  auto* item = object.Find(key);
  return item && item->kind == Json::Kind::kString ? item->text : std::string{};
}

bool Hex(std::string_view value, std::size_t size) {
  return value.size() == size && value.find_first_not_of("0123456789abcdef") == value.npos;
}

struct Handle {
  HINTERNET value{};
  ~Handle() { if (value) WinHttpCloseHandle(value); }
};
}  // namespace

std::optional<Login> ParseLogin(std::string_view bytes) {
  Json object;
  if (!Read(bytes, object, 2)) return {};
  Login result{String(object, "request"), String(object, "secret")};
  if (!Hex(result.request, 32) || !Hex(result.secret, 64)) return {};
  return result;
}

bool LoginPending(std::string_view bytes) {
  Json object;
  if (!Read(bytes, object, 1)) return false;
  auto* pending = object.Find("pending");
  return pending && pending->kind == Json::Kind::kBoolean && pending->text == "true";
}

std::optional<std::string> ParseTicket(std::string_view bytes) {
  Json object;
  if (!Read(bytes, object, 3) || !ValidUid(String(object, "root")) ||
      String(object, "app") != apptraverse::profile::kApplicationId) return {};
  auto code = String(object, "code");
  if (!Hex(code, 64)) return {};
  return code;
}

LoginResponse PostLogin(std::wstring_view action, std::string_view body) {
  if (action != L"start" && action != L"poll") return {};
  std::string_view origin = apptraverse::profile::kAccountsUrl;
  std::wstring address(origin.begin(), origin.end());
  auto host = address.substr(8);
  auto route = L"/cabinet/api/app-login/" + std::wstring(action);
  Handle session{WinHttpOpen(L"Guest Counter/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                             WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
  if (!session.value || !WinHttpSetTimeouts(session.value, 5000, 5000, 5000, 5000)) return {};
  Handle connection{WinHttpConnect(session.value, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0)};
  if (!connection.value) return {};
  Handle request{WinHttpOpenRequest(connection.value, L"POST", route.c_str(), nullptr,
                                   WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
  DWORD disable = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES;
  if (!request.value ||
      !WinHttpSetOption(request.value, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable))) return {};
  auto headers = L"Content-Type: application/json\r\nOrigin: " + address + L"\r\nX-AppTraverse: 1\r\n";
  auto length = static_cast<DWORD>(body.size());
  if (!WinHttpSendRequest(request.value, headers.c_str(), -1L,
                          const_cast<char*>(body.data()), length, length, 0) ||
      !WinHttpReceiveResponse(request.value, nullptr)) return {};
  DWORD status{}, bytes = sizeof(status);
  if (!WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           WINHTTP_HEADER_NAME_BY_INDEX, &status, &bytes, WINHTTP_NO_HEADER_INDEX)) return {};
  if (status != 200) return {status, {}};
  std::string result;
  for (;;) {
    char chunk[1024];
    DWORD count{};
    if (!WinHttpReadData(request.value, chunk, sizeof(chunk), &count)) return {};
    if (!count) break;
    if (result.size() + count > 4096) return {};
    result.append(chunk, count);
  }
  return {status, std::move(result)};
}
}  // namespace guest_counter
