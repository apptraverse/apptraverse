#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace guest_counter {
struct Login {
  std::string request, secret;
};
struct LoginResponse {
  unsigned status{};
  std::string body;
};
LoginResponse PostLogin(std::wstring_view action, std::string_view body);
std::optional<Login> ParseLogin(std::string_view bytes);
bool LoginPending(std::string_view bytes);
std::optional<std::string> ParseTicket(std::string_view bytes);
}  // namespace guest_counter
