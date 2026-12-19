#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "common/calendar_data.h"

namespace apptraverse::example::calendar {

enum class CalendarCommand { Connect, Refresh, Disconnect };
enum class CalendarStatus {
  Unconfigured, Disconnected, Connecting, Ready, Reconnect, Offline, AuthorizationFailed, PrimaryReady,
};

struct CalendarSnapshot {
  CalendarStatus status;
  std::vector<CalendarEvent> events;
  bool clear_user_state{};
  std::string cache_owner;
};

class CalendarService {
 public:
  // Publications run on the service thread. The consumer posts them to its model queue.
  explicit CalendarService(std::function<void(CalendarSnapshot)> publish);
  ~CalendarService();

  void Submit(CalendarCommand command);

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace apptraverse::example::calendar
