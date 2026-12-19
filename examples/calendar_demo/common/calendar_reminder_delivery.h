#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace apptraverse::example::calendar {

// Runtime presentation acknowledgement. The model owns reminder decisions;
// this adapter remembers only what the native notification boundary accepted.
class CalendarReminderDelivery {
 public:
  void Update(bool enabled, std::uint64_t sequence, std::string_view id,
              std::string_view title, std::string_view url) {
    if (!enabled || id.empty()) {
      displayed_id_.clear();
      active_url_.clear();
      pending_id_.clear();
      pending_title_.clear();
      pending_url_.clear();
    } else if (displayed_id_.empty() || sequence != displayed_sequence_) {
      pending_sequence_ = sequence;
      pending_id_ = id;
      pending_title_ = title;
      pending_url_ = url;
    } else {
      // The same delivered group can project a surviving meeting after a
      // cancellation. Keep its click target current without a second balloon.
      displayed_id_ = id;
      active_url_ = url;
      pending_id_.clear();
      pending_title_.clear();
      pending_url_.clear();
    }
  }

  template <class Notify>
  bool TryDeliver(Notify&& notify) {
    if (pending_id_.empty() || !notify(pending_title_)) return false;
    displayed_sequence_ = pending_sequence_;
    displayed_id_ = std::move(pending_id_);
    active_url_ = std::move(pending_url_);
    pending_id_.clear();
    pending_title_.clear();
    pending_url_.clear();
    return true;
  }

  std::string const& displayed_id() const { return displayed_id_; }
  std::uint64_t displayed_sequence() const { return displayed_sequence_; }
  std::string const& active_url() const { return active_url_; }

 private:
  std::uint64_t displayed_sequence_{};
  std::uint64_t pending_sequence_{};
  std::string displayed_id_;
  std::string active_url_;
  std::string pending_id_;
  std::string pending_title_;
  std::string pending_url_;
};

}  // namespace apptraverse::example::calendar
