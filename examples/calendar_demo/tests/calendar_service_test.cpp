#include "calendar_service.h"
#include "calendar_fixture_events.h"
#include "windows/google_oauth.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <utility>

namespace {

using namespace apptraverse::example::calendar;
using namespace std::chrono_literals;

int PutFixtureEnvironment(char const* key, char const* value) {
#ifdef _WIN32
  return _putenv_s(key, value);
#else
  return *value ? setenv(key, value, 1) : unsetenv(key);
#endif
}

class Observer {
 public:
  void Publish(CalendarSnapshot snapshot) {
    {
      std::lock_guard lock{mutex_};
      snapshot_ = std::move(snapshot);
      ++publications_;
      if (snapshot_.clear_user_state) ++invalidations_;
    }
    wake_.notify_one();
  }

  bool WaitFor(CalendarStatus status, unsigned publications, CalendarSnapshot& snapshot) {
    std::unique_lock lock{mutex_};
    if (!wake_.wait_for(lock, 5s, [&] {
          return snapshot_.status == status && publications_ >= publications;
        })) {
      std::fprintf(stderr, "Expected calendar state %d, saw %d\n",
                   static_cast<int>(status), static_cast<int>(snapshot_.status));
      return false;
    }
    snapshot = snapshot_;
    return true;
  }

  unsigned invalidations() {
    std::lock_guard lock{mutex_};
    return invalidations_;
  }

 private:
  std::mutex mutex_;
  std::condition_variable wake_;
  unsigned publications_{};
  unsigned invalidations_{};
  CalendarSnapshot snapshot_{CalendarStatus::Unconfigured, {}};
};

#ifdef _WIN32
bool VerifyQueuedLogout(std::filesystem::path const& marker) {
  auto const client_id = "calendar-queued-logout-" + marker.filename().string();
  auto const* previous_client = std::getenv("APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_ID");
  struct RestoreClient {
    std::string previous;
    std::string synthetic;
    ~RestoreClient() {
      _putenv_s("APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_ID", previous.c_str());
      _putenv_s("APPTRAVERSE_CALENDAR_FIXTURE_REAL_GOOGLE", "");
      DeleteGoogleRefreshToken(synthetic);
    }
  } restore{previous_client ? previous_client : "", client_id};
  if (_putenv_s("APPTRAVERSE_GOOGLE_CALENDAR_CLIENT_ID", client_id.c_str()) ||
      _putenv_s("APPTRAVERSE_CALENDAR_FIXTURE_REAL_GOOGLE", "1")) return false;
  {
    std::ofstream offline{marker};
    if (!offline) return false;
  }
  if (!SaveGoogleRefreshToken(client_id, "synthetic-queued-logout")) return false;
  {
    CalendarService service{[](CalendarSnapshot) {}};
    service.Submit(CalendarCommand::Disconnect);
    // Destroy immediately, allowing both a queued command and an already
    // dispatched command to race with worker cancellation.
  }
  auto const remaining = LoadGoogleRefreshToken(client_id);
  std::filesystem::remove(marker);
  return !remaining.error && remaining.token.empty();
}
#endif

}  // namespace

int main() {
  auto const marker = std::filesystem::temp_directory_path() /
      ("calendar-offline-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  struct FixtureMarker {
    std::filesystem::path path;
    std::string previous;
    std::string previous_real;
    ~FixtureMarker() {
      PutFixtureEnvironment("APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE", previous.c_str());
      PutFixtureEnvironment("APPTRAVERSE_CALENDAR_FIXTURE_REAL_GOOGLE", previous_real.c_str());
      std::error_code error;
      std::filesystem::remove(path, error);
    }
  } cleanup{marker, std::getenv("APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE")
      ? std::getenv("APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE") : "",
      std::getenv("APPTRAVERSE_CALENDAR_FIXTURE_REAL_GOOGLE")
      ? std::getenv("APPTRAVERSE_CALENDAR_FIXTURE_REAL_GOOGLE") : ""};
  if (PutFixtureEnvironment("APPTRAVERSE_CALENDAR_FIXTURE_REAL_GOOGLE", "")) return 1;
  if (PutFixtureEnvironment("APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE", marker.string().c_str())) return 1;
#ifdef _WIN32
  if (!VerifyQueuedLogout(marker)) {
    std::fputs("Queued logout did not clear its synthetic credential at shutdown\n", stderr);
    return 1;
  }
#endif
  Observer observer;
  CalendarService service{[&](CalendarSnapshot snapshot) { observer.Publish(std::move(snapshot)); }};
  CalendarSnapshot snapshot{CalendarStatus::Unconfigured, {}};
  if (!observer.WaitFor(CalendarStatus::Ready, 1, snapshot) || snapshot.cache_owner != "calendar-fixture-client" ||
      observer.invalidations() != 0 || snapshot.events.size() != kFixtureEventCount ||
      std::count_if(snapshot.events.begin(), snapshot.events.end(),
                    [](auto const& event) { return event.all_day; }) != 1) {
    return 1;
  }

  auto const initial_events = snapshot.events;
  service.Submit(CalendarCommand::Refresh);
  if (!observer.WaitFor(CalendarStatus::Ready, 2, snapshot) || snapshot.events != initial_events) {
    return 1;
  }

  {
    std::ofstream offline{marker};
    if (!offline) return 1;
  }
  service.Submit(CalendarCommand::Refresh);
  if (!observer.WaitFor(CalendarStatus::Offline, 3, snapshot) ||
      snapshot.events != initial_events || snapshot.clear_user_state ||
      snapshot.cache_owner != "calendar-fixture-client" || observer.invalidations() != 0) return 1;
  std::filesystem::remove(marker);
  service.Submit(CalendarCommand::Refresh);
  if (!observer.WaitFor(CalendarStatus::Ready, 4, snapshot) || snapshot.clear_user_state ||
      snapshot.events.size() != kFixtureEventCount || snapshot.events == initial_events ||
      snapshot.events.front().title != "Focus day after reconnect" ||
      observer.invalidations() != 0) return 1;

  service.Submit(CalendarCommand::Disconnect);
  if (!observer.WaitFor(CalendarStatus::Disconnected, 5, snapshot) || !snapshot.events.empty() ||
      !snapshot.clear_user_state || observer.invalidations() != 1) {
    return 1;
  }

  service.Submit(CalendarCommand::Connect);
  if (!observer.WaitFor(CalendarStatus::Ready, 6, snapshot) || snapshot.events.size() != kFixtureEventCount ||
      snapshot.clear_user_state || observer.invalidations() != 2) {
    return 1;
  }
  {
    std::ofstream offline{marker};
    if (!offline) return 1;
  }
  Observer cold_observer;
  CalendarService cold{[&](CalendarSnapshot update) { cold_observer.Publish(std::move(update)); }};
  if (!cold_observer.WaitFor(CalendarStatus::Offline, 1, snapshot) ||
      !snapshot.events.empty() || snapshot.clear_user_state ||
      snapshot.cache_owner != "calendar-fixture-client") return 1;
  cold.Submit(CalendarCommand::Connect);
  if (!cold_observer.WaitFor(CalendarStatus::Offline, 3, snapshot) ||
      !snapshot.events.empty() || cold_observer.invalidations() != 1) return 1;
  std::filesystem::remove(marker);
  cold.Submit(CalendarCommand::Refresh);
  if (!cold_observer.WaitFor(CalendarStatus::Ready, 4, snapshot) ||
      snapshot.events.size() != kFixtureEventCount || snapshot.clear_user_state) return 1;
  return 0;
}
