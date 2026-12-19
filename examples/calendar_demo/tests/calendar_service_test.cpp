#include "calendar_service.h"
#include "calendar_fixture_events.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <utility>

namespace {

using namespace apptraverse::example::calendar;
using namespace std::chrono_literals;

class Observer {
 public:
  void Publish(CalendarSnapshot snapshot) {
    {
      std::lock_guard lock{mutex_};
      snapshot_ = std::move(snapshot);
      ++publications_;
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

 private:
  std::mutex mutex_;
  std::condition_variable wake_;
  unsigned publications_{};
  CalendarSnapshot snapshot_{CalendarStatus::Unconfigured, {}};
};

}  // namespace

int main() {
  Observer observer;
  CalendarService service{[&](CalendarSnapshot snapshot) { observer.Publish(std::move(snapshot)); }};
  CalendarSnapshot snapshot{CalendarStatus::Unconfigured, {}};
  if (!observer.WaitFor(CalendarStatus::Ready, 1, snapshot) || snapshot.events.size() != kFixtureEventCount ||
      std::count_if(snapshot.events.begin(), snapshot.events.end(),
                    [](auto const& event) { return event.all_day; }) != 1) {
    return 1;
  }

  auto const initial_events = snapshot.events;
  service.Submit(CalendarCommand::Refresh);
  if (!observer.WaitFor(CalendarStatus::Ready, 2, snapshot) || snapshot.events != initial_events) {
    return 1;
  }

  service.Submit(CalendarCommand::Disconnect);
  if (!observer.WaitFor(CalendarStatus::Disconnected, 3, snapshot) || !snapshot.events.empty()) {
    return 1;
  }

  service.Submit(CalendarCommand::Connect);
  if (!observer.WaitFor(CalendarStatus::Ready, 4, snapshot) || snapshot.events.size() != kFixtureEventCount) {
    return 1;
  }
  return 0;
}
