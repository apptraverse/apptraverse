#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "common/calendar_data.h"

namespace apptraverse::example::calendar {

inline constexpr std::size_t kDemoEventCount = 24;

enum class CalendarCommand { Connect, Refresh, Disconnect };
enum class CalendarStatus {
  Unconfigured, Disconnected, Connecting, Ready, Reconnect, Offline, AuthorizationFailed, PrimaryReady,
};

struct CalendarSnapshot {
  CalendarStatus status;
  std::vector<CalendarEvent> events;
};

class CalendarService {
 public:
  // Publications run on the service thread. The consumer posts them to its model queue.
  explicit CalendarService(std::function<void(CalendarSnapshot)> publish, bool demo = false);
  ~CalendarService();

  void Submit(CalendarCommand command);

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace apptraverse::example::calendar
