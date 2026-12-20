#include "calendar_service.h"
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
#include "tests/calendar_fixture_events.h"
#include <filesystem>
#include <fstream>
#include <optional>
#endif

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <iterator>
#include <mutex>
#include <set>
#include <stop_token>
#include <thread>
#include <utility>

#include "windows/google_oauth.h"

namespace apptraverse::example::calendar {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
constexpr auto kRefreshInterval = 5min;
constexpr auto kEventWindow = std::chrono::days{30};

std::int64_t UnixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
}

std::string Environment(char const* key) {
  auto const* value = std::getenv(key);
  return value ? value : "";
}

struct EventsResult {
  unsigned status;
  bool primary_only{};
  std::vector<CalendarEvent> events;
};

template <class Page, class Path, class Parse, class Collect>
unsigned ReadPages(std::string_view access_token, std::stop_token stop,
                   Path path_for, Parse parse, Collect collect) {
  std::set<std::string> page_tokens;
  std::string page_token;
  do {
    if (stop.stop_requested()) return 0;
    auto const path = path_for(page_token);
    auto const response = GetGoogleCalendar(std::wstring(path.begin(), path.end()),
                                            access_token, stop);
    if (response.status != 200) return response.status;
    Page page;
    if (!parse(response.body, page)) return 0;
    collect(page);
    page_token = std::move(page.next_page_token);
    if (!page_token.empty() && !page_tokens.insert(page_token).second) return 0;
  } while (!page_token.empty());
  return 200;
}

EventsResult FetchEvents(std::string_view access_token, std::stop_token stop) {
  std::set<std::string> calendars;
  auto const list_status = ReadPages<GoogleCalendarListPage>(
      access_token, stop, GoogleCalendarListPath, ParseGoogleCalendarListPage,
      [&](GoogleCalendarListPage& page) {
        calendars.insert(std::make_move_iterator(page.selected_ids.begin()),
                         std::make_move_iterator(page.selected_ids.end()));
      });
  // Earlier installations have a stored grant for events only. Keep their
  // primary events visible and let the user authorize the additional calendars.
  if (list_status == 403) {
    calendars = {"primary"};
  } else if (list_status != 200) {
    return {list_status, false, {}};
  }

  EventsResult result{200, list_status == 403, {}};
  auto const begin = UnixNow();
  auto const end = begin + std::chrono::seconds{kEventWindow}.count();
  for (auto const& calendar : calendars) {
    auto const offset = result.events.size();
    auto const status = ReadPages<GoogleCalendarPage>(access_token, stop,
        [&](std::string_view token) { return GoogleCalendarEventsPath(begin, end, token, calendar); },
        ParseGoogleCalendarPage, [&](GoogleCalendarPage& page) {
          for (auto& event : page.events) {
            event.id = calendar + "\n" + event.id;
            result.events.push_back(std::move(event));
          }
        });
    if (!result.primary_only && (status == 404 || status == 410)) {
      // A subscription can disappear between listing the calendars and reading it.
      result.events.resize(offset);
      continue;
    }
    if (status != 200) return {status, false, {}};
  }
  std::stable_sort(result.events.begin(), result.events.end(), [](auto const& a, auto const& b) {
    return a.start_unix_seconds < b.start_unix_seconds;
  });
  return result;
}

#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
bool FixtureOffline() {
  auto const path = Environment("APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE");
  if (path.empty()) return false;
  std::error_code error;
  bool const exists = std::filesystem::exists(path, error);
  return exists || static_cast<bool>(error);
}

bool FixtureRealGoogle() {
  return Environment("APPTRAVERSE_CALENDAR_FIXTURE_REAL_GOOGLE") == "1";
}

std::optional<std::int64_t> FixtureReorderTime() {
  auto const path = Environment("APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE");
  if (path.empty()) return std::nullopt;
  // Both processes build the same rows, even if the cold start crosses midnight.
  std::ifstream input{path + ".reorder"};
  std::int64_t epoch;
  if (!(input >> epoch)) return std::nullopt;
  return epoch;
}

std::vector<CalendarEvent> FixtureEvents(std::optional<std::int64_t> reorder_time) {
  auto const now = reorder_time.value_or(UnixNow());
  auto const day_seconds = std::chrono::seconds{std::chrono::days{1}}.count();
  auto const wall_clock = static_cast<std::time_t>(now);
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &wall_clock);
#else
  localtime_r(&wall_clock, &local);
#endif
  auto const local_date = std::chrono::year{local.tm_year + 1900} /
      std::chrono::month{static_cast<unsigned>(local.tm_mon + 1)} /
      std::chrono::day{static_cast<unsigned>(local.tm_mday)};
  auto const midnight = std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::sys_days{local_date}.time_since_epoch()).count();
  auto const sync_start = now + (reorder_time ? 600 : 75);
  auto const focus_end = midnight + (reorder_time ? 2 : 1) * day_seconds;
  std::vector<CalendarEvent> events{{"focus-day", "Focus day", {}, midnight, focus_end, true},
          {"team-sync", kLongFixtureTitle, {}, sync_start, sync_start + 1800, false},
          {"design-review", "Design review", {}, now + 7200, now + 9000, false}};
  for (std::size_t i = events.size(); i < kFixtureEventCount; ++i) {
    auto const start = now + static_cast<std::int64_t>(i) * 7200;
    auto const serial = std::to_string(i - 2);
    events.push_back({"session-" + serial, "Session " + serial, {}, start, start + 1800, false});
  }
  if (reorder_time) {
    // Rows 3 and 4 render identically and retain distinct meeting identities.
    events[4].title = events[3].title;
    events[4].start_unix_seconds = events[3].start_unix_seconds;
    events[4].end_unix_seconds = events[3].end_unix_seconds;
  }
  return events;
}
#endif

}  // namespace

class CalendarService::Impl {
 public:
  explicit Impl(std::function<void(CalendarSnapshot)> publish)
      : publish_{std::move(publish)},
        credentials_{Environment("APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_ID"),
                     Environment("APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_SECRET")},
        worker_{[this](std::stop_token stop) { Run(stop); }} {}

  ~Impl() {
    worker_.request_stop();
    {
      std::lock_guard lock{mutex_};
      active_.request_stop();
    }
    wake_.notify_all();
    worker_.join();
    // A requested logout can still be waiting when shutdown stops the worker.
    // The model already cleared USER at command ingress. Complete the local
    // credential deletion here so the next launch cannot silently reconnect.
    if (std::find(commands_.begin(), commands_.end(), CalendarCommand::Disconnect) != commands_.end() &&
        !DeleteLocalGrant()) {
      std::fputs("Calendar: local credential deletion failed during shutdown.\n", stderr);
    }
  }

  void Submit(CalendarCommand command) {
    {
      std::lock_guard lock{mutex_};
      if (command == CalendarCommand::Disconnect) {
        active_.request_stop();
        commands_.clear();
      }
      commands_.push_back(command);
    }
    wake_.notify_all();
  }

 private:
  void Run(std::stop_token stop) {
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    if (!FixtureRealGoogle()) ReadCalendar(stop);
    else
#endif
    {
      if (credentials_.client_id.empty()) {
        Publish(CalendarStatus::Unconfigured);
      } else {
        auto stored = LoadGoogleRefreshToken(credentials_.client_id);
        refresh_token_ = std::move(stored.token);
        auto const status = refresh_token_.empty() ? CalendarStatus::Disconnected
                                                    : CalendarStatus::Connecting;
        Publish(stored.error ? CalendarStatus::AuthorizationFailed : status);
      }
    }

    auto next_refresh = Clock::now();
    while (!stop.stop_requested()) {
      auto command = CalendarCommand::Refresh;
      std::stop_token operation;
      {
        std::unique_lock lock{mutex_};
        auto has_command = [this] { return !commands_.empty(); };
        if (refresh_token_.empty()) {
          wake_.wait(lock, stop, has_command);
        } else {
          wake_.wait_until(lock, stop, next_refresh, has_command);
        }
        if (stop.stop_requested()) {
          return;
        }
        if (!commands_.empty()) {
          command = commands_.front();
          commands_.pop_front();
        }
        active_ = std::stop_source{};
        operation = active_.get_token();
      }

      switch (command) {
        case CalendarCommand::Connect:
          Connect(operation);
          break;
        case CalendarCommand::Refresh:
          ReadCalendar(operation);
          break;
        case CalendarCommand::Disconnect:
          Disconnect(operation);
          break;
      }
      next_refresh = Clock::now() + kRefreshInterval;
    }
  }

  void Connect(std::stop_token stop) {
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    if (!FixtureRealGoogle()) {
      snapshot_.events.clear();
      Publish(CalendarStatus::Connecting, true);
      ReadCalendar(stop);
      return;
    }
#endif
    if (credentials_.client_id.empty()) {
      return;
    }
    auto const upgrading = snapshot_.status == CalendarStatus::PrimaryReady;
    if (!refresh_token_.empty() && !upgrading) {
      ReadCalendar(stop);
      return;
    }
    if (refresh_token_.empty()) {
      snapshot_.events.clear();
      Publish(CalendarStatus::Connecting, true);
    } else {
      Publish(CalendarStatus::Connecting);
    }
    auto token = AuthorizeGoogle(credentials_, stop);
    if (stop.stop_requested()) {
      return;
    }
    if (token.access_token.empty() || token.refresh_token.empty()) {
      Publish(upgrading ? CalendarStatus::PrimaryReady : CalendarStatus::AuthorizationFailed);
      return;
    }
    snapshot_.events.clear();
    Publish(CalendarStatus::Connecting, true);
    if (UseToken(std::move(token))) {
      ReadCalendar(stop);
    }
  }

  bool DeleteLocalGrant() const {
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    if (!FixtureRealGoogle()) return true;
#endif
    return credentials_.client_id.empty() || DeleteGoogleRefreshToken(credentials_.client_id);
  }

  void Disconnect(std::stop_token stop) {
    if (!DeleteLocalGrant()) {
      Publish(CalendarStatus::Offline);
      return;
    }
    auto revoke_token = std::exchange(refresh_token_, {});
    access_token_.clear();
    snapshot_.events.clear();
    Publish(CalendarStatus::Disconnected, true);
    if (!revoke_token.empty() && !stop.stop_requested()) {
      if (!RevokeGoogle(revoke_token, stop)) {
        std::fputs("Calendar: Google token revocation did not complete; local disconnect succeeded.\n", stderr);
      }
    }
  }

  void ReadCalendar(std::stop_token stop) {
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    if (FixtureOffline()) {
      Publish(CalendarStatus::Offline);
      return;
    }
    if (!FixtureRealGoogle()) {
      if (snapshot_.status != CalendarStatus::Ready) {
        auto const reorder_time = FixtureReorderTime();
        snapshot_.events = FixtureEvents(reorder_time);
        if (snapshot_.status == CalendarStatus::Offline) {
          if (reorder_time)
            std::swap(snapshot_.events[3], snapshot_.events[4]);
          else
            snapshot_.events.front().title = "Focus day after reconnect";
        }
      }
      Publish(CalendarStatus::Ready);
      return;
    }
#endif
    if (refresh_token_.empty() || stop.stop_requested()) {
      return;
    }
    if ((access_token_.empty() || Clock::now() >= access_expires_) && !RefreshAccess(stop)) {
      return;
    }
    auto result = FetchEvents(access_token_, stop);
    if (result.status == 401 && !stop.stop_requested()) {
      if (!RefreshAccess(stop)) {
        return;
      }
      result = FetchEvents(access_token_, stop);
    }
    if (stop.stop_requested()) {
      return;
    }
    if (result.status == 200) {
      snapshot_.events = std::move(result.events);
      Publish(result.primary_only ? CalendarStatus::PrimaryReady : CalendarStatus::Ready);
    } else if (result.status == 401) {
      RequireReconnect();
    } else {
      Publish(CalendarStatus::Offline);
    }
  }

  bool RefreshAccess(std::stop_token stop) {
    auto result = RefreshGoogle(credentials_, refresh_token_, stop);
    if (stop.stop_requested()) {
      return false;
    }
    if (result.reconnect) {
      RequireReconnect();
      return false;
    }
    if (result.access_token.empty()) {
      Publish(CalendarStatus::Offline);
      return false;
    }
    return UseToken(std::move(result));
  }

  bool UseToken(GoogleTokenResult token) {
    if (!token.refresh_token.empty() && token.refresh_token != refresh_token_) {
      if (!SaveGoogleRefreshToken(credentials_.client_id, token.refresh_token)) {
        Publish(refresh_token_.empty() ? CalendarStatus::AuthorizationFailed : CalendarStatus::Offline);
        return false;
      }
      refresh_token_ = std::move(token.refresh_token);
    }
    access_token_ = std::move(token.access_token);
    auto const lifetime = std::chrono::seconds{token.expires_in};
    access_expires_ = Clock::now() + lifetime - std::min(lifetime / 2, 30s);
    return true;
  }

  void RequireReconnect() {
    refresh_token_.clear();
    access_token_.clear();
    snapshot_.events.clear();
    auto const removed = DeleteGoogleRefreshToken(credentials_.client_id);
    Publish(removed ? CalendarStatus::Reconnect : CalendarStatus::Offline);
  }

  void Publish(CalendarStatus status, bool clear_user_state = false) {
    snapshot_.status = status;
    snapshot_.clear_user_state = clear_user_state;
    snapshot_.cache_owner = credentials_.client_id;
#ifdef APPTRAVERSE_CALENDAR_TEST_FIXTURE
    if (!FixtureRealGoogle()) snapshot_.cache_owner = "calendar-fixture-client";
#endif
    publish_(snapshot_);
  }

  std::function<void(CalendarSnapshot)> publish_;
  GoogleCredentials const credentials_;
  CalendarSnapshot snapshot_{CalendarStatus::Unconfigured, {}};
  std::string refresh_token_;
  std::string access_token_;
  Clock::time_point access_expires_{};
  std::mutex mutex_;
  std::condition_variable_any wake_;
  std::deque<CalendarCommand> commands_;
  std::stop_source active_;
  std::jthread worker_;
};

CalendarService::CalendarService(std::function<void(CalendarSnapshot)> publish)
    : impl_{std::make_unique<Impl>(std::move(publish))} {}

CalendarService::~CalendarService() = default;

void CalendarService::Submit(CalendarCommand command) {
  impl_->Submit(command);
}

}  // namespace apptraverse::example::calendar
