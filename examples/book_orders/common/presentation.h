#pragma once

#include "session.h"

#include <string_view>

namespace book_orders {

std::vector<Order const*> VisibleOrders(View const& view);
std::string FormatAmount(std::int64_t minor);
bool ParseAmount(std::string_view text, std::int64_t& minor);
std::string FormatDate(std::int64_t time);
std::vector<std::string> SplitBooks(std::string_view text);
std::string JoinBooks(std::vector<std::string> const& books);
std::string Translate(Language language, std::string_view english, std::string_view russian);
std::string StatusText(Language language, std::string_view status);

}  // namespace book_orders
