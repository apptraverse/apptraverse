#include "calendar_data.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <optional>
#include <utility>

#include "google_json.h"

namespace apptraverse::example::calendar {
namespace {

using namespace std::chrono;
using Kind = GoogleJsonValue::Kind;

bool IsDigit(char value) { return value >= '0' && value <= '9'; }

std::optional<unsigned> Decimal(std::string_view digits) {
  unsigned number = 0;
  for (char digit : digits) {
    if (!IsDigit(digit)) return std::nullopt;
    number = number * 10u + static_cast<unsigned>(digit - '0');
  }
  return number;
}

std::optional<sys_days> ParseDate(std::string_view value) {
  if (value.size() != 10 || value[4] != '-' || value[7] != '-') return std::nullopt;
  auto const y = Decimal(value.substr(0, 4));
  auto const m = Decimal(value.substr(5, 2));
  auto const d = Decimal(value.substr(8, 2));
  if (!y || !m || !d || *y == 0) return std::nullopt;
  auto const date = year{static_cast<int>(*y)} / month{*m} / day{*d};
  if (!date.ok()) return std::nullopt;
  return sys_days{date};
}

std::optional<minutes> ParseUtcOffset(std::string_view suffix) {
  // The events.list query explicitly requests UTC for timestamps in the response.
  if (suffix.empty() || suffix == "Z" || suffix == "z") return minutes{0};
  if ((suffix.size() != 5 && (suffix.size() != 6 || suffix[3] != ':')) ||
      (suffix[0] != '+' && suffix[0] != '-')) {
    return std::nullopt;
  }
  auto const h = Decimal(suffix.substr(1, 2));
  auto const m = Decimal(suffix.substr(suffix.size() - 2));
  if (!h || !m || *h > 23 || *m > 59) return std::nullopt;
  auto const offset = hours{*h} + minutes{*m};
  return suffix[0] == '-' ? -offset : offset;
}

std::optional<sys_seconds> ParseDateTime(std::string_view value) {
  if (value.size() < 19 || (value[10] != 'T' && value[10] != 't') ||
      value[13] != ':' || value[16] != ':') {
    return std::nullopt;
  }
  auto const date = ParseDate(value.substr(0, 10));
  auto const h = Decimal(value.substr(11, 2));
  auto const m = Decimal(value.substr(14, 2));
  auto const s = Decimal(value.substr(17, 2));
  if (!date || !h || !m || !s || *h > 23 || *m > 59 || *s > 60) return std::nullopt;

  auto suffix = value.substr(19);
  if (suffix.starts_with('.')) {
    suffix.remove_prefix(1);
    if (suffix.empty() || !IsDigit(suffix.front())) return std::nullopt;
    auto const after_fraction = std::find_if_not(suffix.begin(), suffix.end(), IsDigit);
    suffix.remove_prefix(static_cast<std::size_t>(after_fraction - suffix.begin()));
  }
  auto const offset = ParseUtcOffset(suffix);
  if (!offset) return std::nullopt;
  return *date + hours{*h} + minutes{*m} + seconds{*s} - *offset;
}

struct EventPoint {
  std::int64_t unix_seconds;
  bool date_only;
};

std::optional<EventPoint> ParseEventPoint(GoogleJsonValue const* value) {
  if (!value || value->kind != Kind::kObject) return std::nullopt;
  auto const* date = value->Find("date");
  auto const* time = value->Find("dateTime");
  if (date && !time && date->kind == Kind::kString) {
    if (auto const parsed = ParseDate(date->text)) {
      return EventPoint{duration_cast<seconds>(parsed->time_since_epoch()).count(), true};
    }
  }
  if (time && !date && time->kind == Kind::kString) {
    if (auto const parsed = ParseDateTime(time->text)) {
      return EventPoint{parsed->time_since_epoch().count(), false};
    }
  }
  return std::nullopt;
}

bool IsUnreserved(unsigned char value) {
  return (value >= '0' && value <= '9') || (value >= 'a' && value <= 'z') ||
         (value >= 'A' && value <= 'Z') || value == '-' || value == '.' ||
         value == '_' || value == '~';
}

bool IsHttpsMeetingUrl(std::string_view url) {
  constexpr std::string_view kScheme = "https://";
  if (url.size() <= kScheme.size() ||
      !std::equal(kScheme.begin(), kScheme.end(), url.begin(), [](char a, char b) {
        return a == b || (b >= 'A' && b <= 'Z' && a == b - 'A' + 'a');
      }) ||
      std::any_of(url.begin(), url.end(), [](unsigned char byte) {
        return byte <= 0x20 || byte == 0x7f || byte == '\\';
      })) {
    return false;
  }

  auto const address = url.substr(kScheme.size());
  auto const authority = address.substr(0, address.find_first_of("/?#"));
  return !authority.empty() && authority.front() != ':' &&
         std::all_of(authority.begin(), authority.end(), [](unsigned char byte) {
           return IsUnreserved(byte) || byte == ':' || byte == '[' || byte == ']';
         });
}

std::string MeetingUrl(GoogleJsonValue const& event) {
  auto const* direct = event.Find("hangoutLink");
  if (direct && direct->kind == Kind::kString && IsHttpsMeetingUrl(direct->text)) return direct->text;

  auto const* conference = event.Find("conferenceData");
  auto const* points = conference ? conference->Find("entryPoints") : nullptr;
  if (!points || points->kind != Kind::kArray) return {};
  for (auto const& point : points->array) {
    auto const* type = point.Find("entryPointType");
    auto const* uri = point.Find("uri");
    if (type && type->kind == Kind::kString && type->text == "video" && uri &&
        uri->kind == Kind::kString && IsHttpsMeetingUrl(uri->text)) {
      return uri->text;
    }
  }
  return {};
}

bool AppendEvent(GoogleJsonValue const& object, std::vector<CalendarEvent>& events) {
  if (object.kind != Kind::kObject) return false;
  if (auto const* status = object.Find("status")) {
    if (status->kind != Kind::kString) return false;
    if (status->text == "cancelled") return true;
  }

  auto const* id = object.Find("id");
  auto const* title = object.Find("summary");
  auto const start = ParseEventPoint(object.Find("start"));
  auto const end = ParseEventPoint(object.Find("end"));
  if (!id || id->kind != Kind::kString || id->text.empty() ||
      (title && title->kind != Kind::kString) || !start || !end ||
      start->date_only != end->date_only || start->unix_seconds > end->unix_seconds) {
    return false;
  }
  events.push_back(CalendarEvent{id->text, title ? title->text : std::string{},
                                 MeetingUrl(object), start->unix_seconds,
                                 end->unix_seconds, start->date_only});
  return true;
}

std::string UtcTimestamp(std::int64_t unix_seconds) {
  auto const timestamp = sys_seconds{seconds{unix_seconds}};
  if (timestamp < sys_days{year{1} / January / 1} ||
      timestamp >= sys_days{year{9999} / December / 31} + days{1}) {
    return {};
  }
  auto const midnight = floor<days>(timestamp);
  year_month_day const date{midnight};
  hh_mm_ss const time{timestamp - midnight};
  char text[21];
  int const count = std::snprintf(text, sizeof text, "%04d-%02u-%02uT%02d:%02d:%02dZ",
                                  static_cast<int>(date.year()), static_cast<unsigned>(date.month()),
                                  static_cast<unsigned>(date.day()), static_cast<int>(time.hours().count()),
                                  static_cast<int>(time.minutes().count()), static_cast<int>(time.seconds().count()));
  return count == 20 ? std::string{text, 20} : std::string{};
}

void AppendQueryValue(std::string& path, std::string_view value) {
  constexpr char kHex[] = "0123456789ABCDEF";
  for (unsigned char byte : value) {
    if (IsUnreserved(byte)) {
      path += static_cast<char>(byte);
    } else {
      path += '%';
      path += kHex[byte >> 4];
      path += kHex[byte & 15];
    }
  }
}

bool ReadNextPageToken(GoogleJsonValue const& page, std::string& value) {
  auto const* next = page.Find("nextPageToken");
  if (!next) return true;
  if (next->kind != Kind::kString) return false;
  value = next->text;
  return true;
}

void AppendPageToken(std::string& path, std::string_view page_token) {
  if (!page_token.empty()) {
    path += "&pageToken=";
    AppendQueryValue(path, page_token);
  }
}

}  // namespace

bool ParseGoogleCalendarPage(std::string_view json, GoogleCalendarPage& result) {
  GoogleJsonValue object;
  if (!ParseGoogleJson(json, object) || object.kind != Kind::kObject || object.Find("error")) {
    return false;
  }
  GoogleCalendarPage page;
  if (!ReadNextPageToken(object, page.next_page_token)) return false;
  if (auto const* events = object.Find("items")) {
    if (events->kind != Kind::kArray) return false;
    page.events.reserve(events->array.size());
    for (auto const& event : events->array) {
      if (!AppendEvent(event, page.events)) return false;
    }
  } else {
    auto const* kind = object.Find("kind");
    if (!kind || kind->kind != Kind::kString || kind->text != "calendar#events") return false;
  }
  result = std::move(page);
  return true;
}

bool ParseGoogleCalendarListPage(std::string_view json, GoogleCalendarListPage& result) {
  GoogleJsonValue object;
  if (!ParseGoogleJson(json, object) || object.kind != Kind::kObject || object.Find("error")) {
    return false;
  }
  auto const* kind = object.Find("kind");
  if (!kind || kind->kind != Kind::kString || kind->text != "calendar#calendarList") return false;
  GoogleCalendarListPage page;
  if (!ReadNextPageToken(object, page.next_page_token)) return false;
  if (auto const* items = object.Find("items")) {
    if (items->kind != Kind::kArray) return false;
    for (auto const& calendar : items->array) {
      if (calendar.kind != Kind::kObject) return false;
      auto const* selected = calendar.Find("selected");
      if (!selected) continue;
      if (selected->kind != Kind::kBoolean) return false;
      if (selected->text == "false") continue;
      auto const* role = calendar.Find("accessRole");
      auto const* id = calendar.Find("id");
      if (!role || role->kind != Kind::kString || !id ||
          id->kind != Kind::kString || id->text.empty()) return false;
      if (role->text == "reader" || role->text == "writer" || role->text == "owner" ||
          role->text == "writerWithoutPrivateAccess") {
        page.selected_ids.push_back(id->text);
      }
    }
  }
  result = std::move(page);
  return true;
}

std::string GoogleCalendarListPath(std::string_view page_token) {
  std::string path = "/calendar/v3/users/me/calendarList?showHidden=false&maxResults=250"
                     "&fields=kind,nextPageToken,items(id,selected,accessRole)";
  AppendPageToken(path, page_token);
  return path;
}

std::string GoogleCalendarEventsPath(std::int64_t time_min_unix_seconds,
                                     std::int64_t time_max_unix_seconds,
                                     std::string_view page_token, std::string_view calendar_id) {
  if (time_min_unix_seconds >= time_max_unix_seconds || calendar_id.empty()) return {};
  auto const minimum = UtcTimestamp(time_min_unix_seconds);
  auto const maximum = UtcTimestamp(time_max_unix_seconds);
  if (minimum.empty() || maximum.empty()) return {};

  std::string path = "/calendar/v3/calendars/";
  AppendQueryValue(path, calendar_id);
  path += "/events?singleEvents=true&showDeleted=false&orderBy=startTime&timeZone=UTC&maxResults=250"
          "&fields=kind,nextPageToken,items(id,summary,status,start,end,hangoutLink,"
          "conferenceData(entryPoints(entryPointType,uri)))&timeMin=";
  AppendQueryValue(path, minimum);
  path += "&timeMax=";
  AppendQueryValue(path, maximum);
  AppendPageToken(path, page_token);
  return path;
}

}  // namespace apptraverse::example::calendar
