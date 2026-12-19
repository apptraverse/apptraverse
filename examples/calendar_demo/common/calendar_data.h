#ifndef APPTRAVERSE_EXAMPLES_CALENDAR_DEMO_CALENDAR_DATA_H_
#define APPTRAVERSE_EXAMPLES_CALENDAR_DEMO_CALENDAR_DATA_H_

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace apptraverse::example::calendar {

struct CalendarEvent {
  std::string id;
  std::string title;
  std::string meeting_url;
  // For all-day events these are UTC midnight date anchors. The end is exclusive.
  std::int64_t start_unix_seconds{};
  std::int64_t end_unix_seconds{};
  bool all_day{};

  bool operator==(CalendarEvent const&) const = default;
};

struct GoogleCalendarPage {
  std::vector<CalendarEvent> events;
  std::string next_page_token;
};

struct GoogleCalendarListPage {
  std::vector<std::string> selected_ids;
  std::string next_page_token;
};

// Reads one page of a full events.list snapshot. Cancelled events are omitted.
// On failure the caller keeps its existing page or published snapshot.
[[nodiscard]] bool ParseGoogleCalendarPage(std::string_view json,
                                           GoogleCalendarPage& result);

[[nodiscard]] std::string GoogleCalendarEventsPath(
    std::int64_t time_min_unix_seconds, std::int64_t time_max_unix_seconds,
    std::string_view page_token = {}, std::string_view calendar_id = "primary");

[[nodiscard]] bool ParseGoogleCalendarListPage(std::string_view json, GoogleCalendarListPage& result);
[[nodiscard]] std::string GoogleCalendarListPath(std::string_view page_token = {});

}  // namespace apptraverse::example::calendar

#endif  // APPTRAVERSE_EXAMPLES_CALENDAR_DEMO_CALENDAR_DATA_H_
