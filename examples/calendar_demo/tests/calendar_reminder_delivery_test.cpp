#include <cstdlib>
#include <iostream>
#include <string_view>

#include "common/calendar_reminder_delivery.h"
#ifdef _WIN32
#include "apptraverse/platform/windows/win_notification_area.h"
#endif

namespace {
void Check(bool condition, std::string_view message) {
  if (condition) return;
  std::cerr << "calendar_reminder_delivery_test: " << message << '\n';
  std::exit(EXIT_FAILURE);
}
}  // namespace

int main() {
  using apptraverse::example::calendar::CalendarReminderDelivery;
#ifdef _WIN32
  apptraverse::ui::windows::WinNotificationArea absent_tray;
  Check(!absent_tray.Notify(L"Upcoming meeting", L"Planning"), "uninstalled native tray reports notification failure");
  Check(!absent_tray.SetTooltip(L"Google Calendar"), "uninstalled native tray reports tooltip failure");
#endif
  CalendarReminderDelivery delivery;
  int attempts = 0;
  bool tray_available = false;
  bool native_success = false;
  auto notify = [&](std::string const& title) {
    Check(!title.empty(), "notification has its published title");
    if (!tray_available) return false;
    ++attempts;
    return native_success;
  };

  delivery.Update(true, 1, "first", "Planning", "https://meet.example/first");
  Check(!delivery.TryDeliver(notify) && attempts == 0, "absent tray retains pending reminder");
  Check(delivery.displayed_id().empty() && delivery.active_url().empty(), "absent tray acknowledges nothing");
  tray_available = true;
  Check(!delivery.TryDeliver(notify) && attempts == 1, "native notification failure remains pending");
  Check(delivery.displayed_id().empty() && delivery.active_url().empty(), "failure captures no ID or URL");

  native_success = true;
  delivery.Update(true, 1, "first", "Planning", "https://meet.example/first");
  Check(delivery.TryDeliver(notify) && attempts == 2, "later publication retries successfully");
  Check(delivery.displayed_id() == "first" && delivery.active_url() == "https://meet.example/first",
        "successful notification captures ID and URL");
  delivery.Update(true, 1, "first", "Planning", "https://meet.example/first");
  Check(!delivery.TryDeliver(notify) && attempts == 2, "duplicate publication sends no balloon");
  delivery.Update(true, 1, "survivor", "Remaining meeting", "https://meet.example/survivor");
  Check(!delivery.TryDeliver(notify) && attempts == 2 && delivery.displayed_id() == "survivor" &&
        delivery.active_url() == "https://meet.example/survivor", "same delivered group updates its click target");

  delivery.Update(true, 2, "next", "Review", "https://meet.example/next");
  tray_available = false;
  Check(!delivery.TryDeliver(notify), "Explorer loss leaves next reminder pending");
  tray_available = true;
  Check(delivery.TryDeliver(notify) && attempts == 3, "Explorer reinstall retries pending reminder without publication");
  Check(!delivery.TryDeliver(notify) && attempts == 3, "Explorer reinstall does not duplicate a delivered reminder");

  delivery.Update(true, 2, {}, {}, {});
  Check(delivery.displayed_id().empty() && delivery.active_url().empty(), "empty model reminder clears delivery state");
  delivery.Update(true, 2, "next", "Review", "https://meet.example/next");
  Check(delivery.TryDeliver(notify) && attempts == 4, "same identity is eligible after reset");
  delivery.Update(false, 2, "next", "Review", "https://meet.example/next");
  Check(delivery.displayed_id().empty() && delivery.active_url().empty() && !delivery.TryDeliver(notify),
        "disconnected state clears delivered and pending notifications");

  delivery.Update(true, 3, "pending", "Later", "https://meet.example/later");
  delivery.Update(false, 3, "pending", "Later", "https://meet.example/later");
  Check(!delivery.TryDeliver(notify) && attempts == 4, "disconnect drops an undelivered reminder");
  delivery.Update(true, 4, "next", "Review", "https://meet.example/next");
  Check(delivery.TryDeliver(notify) && attempts == 5, "new reminder sequence is eligible for the same meeting identity");
  return EXIT_SUCCESS;
}
