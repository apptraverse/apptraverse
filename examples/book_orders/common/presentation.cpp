#include "presentation.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <limits>
#include <tuple>

namespace book_orders {
namespace {

std::string_view Trim(std::string_view value) {
  const auto first = value.find_first_not_of(" \t\r\n");
  if (first == value.npos) return {};
  return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}

// The supported UI languages use ASCII and Cyrillic. Preserve other UTF-8 bytes.
std::string Fold(std::string_view input) {
  std::string result;
  for (std::size_t i = 0; i < input.size(); ++i) {
    const auto first = static_cast<unsigned char>(input[i]);
    if (first >= 'A' && first <= 'Z') {
      result += static_cast<char>(first + ('a' - 'A'));
    } else if (first == 0xd0 && i + 1 < input.size()) {
      const auto second = static_cast<unsigned char>(input[i + 1]);
      if (second == 0x81) {
        result += "ё";
      } else if (second >= 0x90 && second <= 0xaf) {
        result += static_cast<char>(second < 0xa0 ? 0xd0 : 0xd1);
        result += static_cast<char>(second < 0xa0 ? second + 0x20 : second - 0x20);
      } else {
        result += input[i];
        continue;
      }
      ++i;
    } else {
      result += input[i];
    }
  }
  return result;
}

bool Matches(Order const& order, std::string const& query) {
  auto contains = [&](std::string_view value) { return Fold(value).find(query) != std::string::npos; };
  return query.empty() || contains(order.id) || contains(order.customer) || contains(order.email) ||
         contains(order.platform) || contains(order.assignee) || contains(order.notes) ||
         contains(order.reference) || std::ranges::any_of(order.books, contains);
}

}  // namespace

std::vector<Order const*> VisibleOrders(View const& view) {
  std::vector<Order const*> result;
  const auto query = Fold(Trim(view.preferences.search));
  for (auto const& order : view.orders) {
    const auto filter = view.preferences.filter;
    if (filter == Filter::Pending && order.completed) continue;
    if (filter == Filter::Completed && !order.completed) continue;
    if (Matches(order, query)) result.push_back(&order);
  }
  std::ranges::sort(result, [&](Order const* left, Order const* right) {
    switch (view.preferences.sort) {
      case Sort::Oldest:
        return std::tie(left->createdAt, left->id) < std::tie(right->createdAt, right->id);
      case Sort::Customer:
        return std::tuple{Fold(left->customer), left->id} < std::tuple{Fold(right->customer), right->id};
      case Sort::Amount:
        return std::tie(left->currency, left->amountMinor, left->id) <
               std::tie(right->currency, right->amountMinor, right->id);
      case Sort::Newest:
        return std::tie(left->createdAt, left->id) > std::tie(right->createdAt, right->id);
    }
    return false;
  });
  return result;
}

std::string FormatAmount(std::int64_t minor) {
  const auto magnitude = minor < 0 ? std::uint64_t(-(minor + 1)) + 1 : std::uint64_t(minor);
  return (minor < 0 ? "-" : "") + std::to_string(magnitude / 100) + "." +
         (magnitude % 100 < 10 ? "0" : "") + std::to_string(magnitude % 100);
}

bool ParseAmount(std::string_view text, std::int64_t& minor) {
  text = Trim(text);
  const auto separator = text.find_first_of(".,");
  const auto whole = text.substr(0, separator);
  const auto fractional = separator == text.npos ? std::string_view{} : text.substr(separator + 1);
  if (whole.empty() || fractional.size() > 2 || (separator != text.npos && fractional.empty())) return false;
  std::int64_t units{};
  const auto parsed = std::from_chars(whole.data(), whole.data() + whole.size(), units);
  if (parsed.ec != std::errc{} || parsed.ptr != whole.data() + whole.size() || whole.front() == '-') return false;
  int remainder = 0;
  for (const auto digit : fractional) {
    if (digit < '0' || digit > '9') return false;
    remainder = remainder * 10 + (digit - '0');
  }
  if (fractional.size() == 1) remainder *= 10;
  if (units > (std::numeric_limits<std::int64_t>::max() - remainder) / 100) return false;
  minor = units * 100 + remainder;
  return true;
}

std::string FormatDate(std::int64_t time) {
  if (time <= 0) return {};
  using namespace std::chrono;
  const sys_seconds point{seconds{time}};
  const auto day = floor<days>(point);
  const year_month_day date{day};
  const hh_mm_ss clock{point - day};
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%04d-%02u-%02u %02lld:%02lld UTC",
                int(date.year()), unsigned(date.month()), unsigned(date.day()),
                static_cast<long long>(clock.hours().count()), static_cast<long long>(clock.minutes().count()));
  return buffer;
}

std::vector<std::string> SplitBooks(std::string_view text) {
  std::vector<std::string> books;
  while (!text.empty()) {
    const auto lineEnd = text.find('\n');
    const auto title = Trim(text.substr(0, lineEnd));
    if (!title.empty()) books.emplace_back(title);
    if (lineEnd == text.npos) break;
    text.remove_prefix(lineEnd + 1);
  }
  return books;
}

std::string JoinBooks(std::vector<std::string> const& books) {
  std::string result;
  for (auto const& book : books) {
    if (!result.empty()) result += '\n';
    result += book;
  }
  return result;
}

std::string Translate(Language language, std::string_view english, std::string_view russian) {
  return std::string(language == Language::Russian ? russian : english);
}

std::string StatusText(Language language, std::string_view status) {
  struct Message { std::string_view code, english, russian; };
  constexpr Message messages[] = {
      {"identity-required", "Connect to Æthernet to continue.", "Для этого нужно подключение к Æthernet."},
      {"invalid-invite", "Check the invitation and the participant ID.", "Проверьте приглашение и ID участника."},
      {"waiting-for-host", "Waiting for the workspace owner.", "Ожидаем подключения владельца."},
      {"joined", "Workspace joined.", "Рабочее пространство подключено."},
      {"invite-ready", "The invitation is ready to copy.", "Приглашение готово. Его можно скопировать."},
      {"permission-denied", "Your role does not allow this action.", "Текущая роль не разрешает это действие."},
      {"member-already-invited", "The participant already has a different role.", "У участника уже есть другая роль."},
      {"workspace-in-use", "This profile already shares a workspace.", "Этот профиль уже использует общее рабочее пространство."},
      {"invite-failed", "Could not issue the invitation.", "Не удалось создать приглашение."},
      {"invalid-input", "Check the order fields.", "Проверьте поля заказа."},
      {"edit-failed", "Could not apply the change.", "Не удалось применить изменение."},
      {"identity-mismatch", "The saved Æthernet identity has changed.", "Сохранённый идентификатор Æthernet изменился."},
      {"profile-in-use", "The profile is already open.", "Профиль уже открыт."},
      {"load-failed", "Could not open the saved workspace.", "Не удалось открыть сохранённое пространство."},
      {"save-failed", "Could not save the workspace.", "Не удалось сохранить рабочее пространство."},
      {"sync-failed", "Workspace synchronization stopped.", "Синхронизация рабочего пространства остановилась."},
  };
  for (auto const& message : messages) {
    if (message.code == status) return Translate(language, message.english, message.russian);
  }
  return std::string(status);
}

}  // namespace book_orders
