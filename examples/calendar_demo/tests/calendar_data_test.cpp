#include "common/calendar_data.h"
#include "common/google_json.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>

namespace {

using namespace apptraverse::example::calendar;
using namespace std::chrono;

void Check(bool condition, std::string_view description) {
  if (condition) return;
  std::cerr << "calendar_data_test: " << description << '\n';
  std::exit(EXIT_FAILURE);
}

std::int64_t UnixSeconds(sys_seconds value) { return value.time_since_epoch().count(); }

void CheckPage() {
  constexpr std::string_view kPage = R"json({
    "kind": "calendar#events",
    "nextPageToken": "opaque/?=+& %",
    "items": [
      {"id":"today", "summary":"Встреча \ud83d\udcc5",
       "start":{"dateTime":"2026-12-18T09:30:00.125-08:00"},
       "end":{"dateTime":"2026-12-18T18:30:00+0100"},
       "conferenceData":{"entryPoints":[
         {"entryPointType":"phone", "uri":"tel:+1234567890"},
         {"entryPointType":"video", "uri":"https://meet.example/call?a=2"}]}},
      {"id":"all-day", "start":{"date":"2026-12-19"}, "end":{"date":"2026-12-21"},
       "hangoutLink":"http://meet.example/cleartext"},
      {"id":"cancelled", "status":"cancelled"},
      {"id":"confirmed", "summary":"confirmed",
       "start":{"dateTime":"2026-12-18T18:00:00", "timeZone":"America/New_York"},
       "end":{"dateTime":"2026-12-18T18:05:00z"},
       "hangoutLink":"HTTPS://meet.example/one", "opaque":[true,false,null,-3.141e+2]}
    ]
  })json";
  GoogleCalendarPage page;
  Check(ParseGoogleCalendarPage(kPage, page), "parse provider response");
  Check(page.next_page_token == "opaque/?=+& %", "preserve opaque page token");
  Check(page.events.size() == 3, "ignore cancelled event without start or end");

  auto const dec18 = sys_days{2026y / December / 18};
  auto const time = UnixSeconds(dec18 + hours{17} + minutes{30});
  Check(page.events[0] == CalendarEvent{"today", "Встреча 📅", "https://meet.example/call?a=2",
                                       time, time, false},
        "expand offsets to UTC, decode UTF-8 and find the video entry point");
  Check(page.events[1] == CalendarEvent{"all-day", {}, {}, UnixSeconds(dec18 + days{1}),
                                       UnixSeconds(dec18 + days{3}), true},
        "retain exclusive all-day date boundary and omit non-HTTPS link");
  Check(page.events[2].meeting_url == "HTTPS://meet.example/one", "accept HTTPS scheme case");
  Check(page.events[2].start_unix_seconds == UnixSeconds(dec18 + hours{18}),
        "interpret offsetless times in the requested response timezone");

  auto const prior = page.events;
  Check(!ParseGoogleCalendarPage(R"({"items":[{"id":"invalid","start":{"date":"2026-02-29"},
                                  "end":{"date":"2026-03-02"}}]})", page),
        "reject impossible dates");
  Check(!ParseGoogleCalendarPage(R"({"error":{"code":403}})", page), "reject API errors");
  Check(!ParseGoogleCalendarPage("{}", page), "reject a response missing the list identity");
  Check(page.events == prior && !page.next_page_token.empty(), "keep prior page after failure");
  Check(ParseGoogleCalendarPage(R"({"kind":"calendar#events"})", page) &&
            page.events.empty() && page.next_page_token.empty(),
        "accept an empty Calendar list with items omitted");
}

void CheckPath() {
  auto const path = GoogleCalendarEventsPath(0, 86400, "opaque/?=+& %");
  Check(path.starts_with("/calendar/v3/calendars/primary/events?singleEvents=true"),
        "use the primary calendar API and expand recurring events");
  Check(path.find("&timeMin=1970-01-01T00%3A00%3A00Z") != path.npos &&
            path.find("&timeMax=1970-01-02T00%3A00%3A00Z") != path.npos,
        "encode the window in UTC");
  Check(path.ends_with("&pageToken=opaque%2F%3F%3D%2B%26%20%25"), "encode page token as data");
  Check(GoogleCalendarEventsPath(86400, 0).empty(), "reject the inverted time window");
  Check(GoogleCalendarEventsPath(0, std::numeric_limits<std::int64_t>::max()).empty(),
        "reject dates outside four-digit RFC 3339 years");
  Check(GoogleCalendarEventsPath(-1, 0).find("1969-12-31T23%3A59%3A59Z") != path.npos,
        "floor timestamps before the Unix epoch to the correct calendar day");
  Check(GoogleCalendarEventsPath(0, 86400, {}, "en.usa#holiday@group.v.calendar.google.com")
            .starts_with("/calendar/v3/calendars/en.usa%23holiday%40group.v.calendar.google.com/events?"),
        "encode a secondary calendar as a single path segment");
}

void CheckSelectedCalendars() {
  GoogleCalendarListPage page;
  Check(ParseGoogleCalendarListPage(R"json({
    "kind":"calendar#calendarList", "nextPageToken":"next+/&",
    "items":[
      {"id":"a@example.com","accessRole":"owner","selected":true},
      {"id":"b@example.com","accessRole":"reader","selected":true},
      {"id":"c@example.com","accessRole":"reader","selected":false},
      {"id":"d@example.com","accessRole":"freeBusyReader","selected":true},
      {"id":"e@example.com","accessRole":"owner"}
    ]})json", page), "parse selected-calendar list");
  Check(page.selected_ids == std::vector<std::string>{"a@example.com", "b@example.com"},
        "fetch selected readable calendars, including shared calendars");
  Check(GoogleCalendarListPath(page.next_page_token).ends_with("&pageToken=next%2B%2F%26"),
        "paginate the calendar list");
  Check(!ParseGoogleCalendarListPage(R"({"error":{"code":403}})", page),
        "an authorization error is not an empty calendar list");
}

void CheckJson() {
  GoogleTokenResponse token;
  constexpr std::string_view kOAuthSuccess = R"({"access_token":"abc", "expires_in":3600,
      "token_type":"Bearer", "scope":"events.readonly", "refresh_token":"refresh"})";
  Check(ParseGoogleTokenResponse(kOAuthSuccess, token) && token.access_token == "abc" &&
            token.expires_in == 3600 && token.token_type == "Bearer" &&
            token.scope == "events.readonly" && token.refresh_token == "refresh" && token.error.empty(),
        "parse OAuth token response");
  Check(!ParseGoogleTokenResponse(R"({"access_token":"abc","expires_in":1.5})", token) &&
            token.refresh_token == "refresh", "reject fractional token expiry and keep prior result");
  Check(ParseGoogleTokenResponse(R"({"error":"invalid_grant","error_description":"Expired"})", token) &&
            token.error == "invalid_grant" && token.access_token.empty(), "parse OAuth rejection");

  GoogleJsonValue value;
  Check(ParseGoogleJson("{\"escaped\\u0020name\": [\"\\b\\f\\r\\t\\n\\/\\\\\\\"\",true]}", value),
        "decode JSON string escapes and escaped member names");
  auto const* array = value.Find("escaped name");
  Check(array && array->array.size() == 2 && array->array[0].text == "\b\f\r\t\n/\\\"" &&
            array->array[1].text == "true", "retain escape and literal values");
  Check(!ParseGoogleJson(R"({"x":1,"\u0078":2})", value), "reject duplicate keys after decoding");
  Check(!ParseGoogleJson(R"({"x":"\ud800"})", value), "reject lone UTF-16 surrogate");
  Check(!ParseGoogleJson("\"\xc0\xaf\"", value), "reject overlong UTF-8");
  Check(!ParseGoogleJson("[01]", value) && !ParseGoogleJson("[0,]", value),
        "reject illegal numbers and trailing separators");
  Check(!ParseGoogleJson(std::string(80, '[') + std::string(80, ']'), value),
        "reject excessively nested responses");
}

}  // namespace

int main() {
  CheckPage();
  CheckPath();
  CheckSelectedCalendars();
  CheckJson();
  return EXIT_SUCCESS;
}
