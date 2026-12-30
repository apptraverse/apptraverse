#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "apptraverse/shared_node.h"
#include "apptraverse/client_local_state.h"
#include "apptraverse/ui/ui_desktop_window.h"
#include "apptraverse/ui/ui_push_button_presenter.h"
#include "apptraverse/ui/ui_text_control.h"

namespace guest_counter {
using namespace apptraverse;

inline constexpr ae::ObjId::Type kApplication = 0x07C10001;
inline constexpr ae::ObjId::Type kChangePrefab = 0x07C10002;
inline constexpr ae::ObjId::Type kAttachPrefab = 0x07C10003;
inline constexpr ae::ObjId::Type kDevice = 0x07C10004;
inline constexpr ae::ObjId::Type kJoinPrefab = 0x07C10005;
inline constexpr ae::ObjId::Type kLeavePrefab = 0x07C10006;
inline constexpr ae::ObjId::Type kStatusPrefab = 0x07C10007;
enum class Operation : std::uint8_t { increment, decrement, reset };
enum class Command : std::uint8_t { join, disconnect, google, share };
enum class Status : std::uint8_t {
  peer_uid, local, shared, connecting, device_uid, denied, unavailable,
  signing_in, confirmation, login_failed, invalid_uid, preparing, joining, disabled, leaving,
  creating
};
class Change;
class Application;

class RoomButton final : public NodeFor<RoomButton, ui::UiPushButton> {
  APPTRAVERSE_NAMED_OBJECT("guest_counter::RoomButton", RoomButton, ui::UiPushButton, 0)
 protected:
  RoomButton() = default;
 public:
  explicit RoomButton(ae::ObjProp prop) : NodeFor{prop} {}
  ae::ObjPtr<Application> application;
  Command command{};
  AE_OBJECT_REFLECT(AE_MMBR(application), AE_MMBR(command))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, application, command); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, application, command); }
  void HandlePushButtonClicked() override;
};

class Counter final : public NodeFor<Counter, SharedNode> {
  APPTRAVERSE_NAMED_OBJECT("guest_counter::Counter", Counter, SharedNode, 0)
 protected:
  Counter() = default;
 public:
  explicit Counter(ae::ObjProp prop) : NodeFor{prop} {}
  std::int64_t value{};
  AE_OBJECT_REFLECT(AE_MMBR(value))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, value); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, value); }
  bool CanApply(Change const& event) const;
  void Apply(Change const& event);
};

class Change final : public EventFor<Counter, Change> {
  APPTRAVERSE_NAMED_OBJECT("guest_counter::Change", Change, Event, 0)
 protected:
  Change() = default;
 public:
  explicit Change(ae::ObjProp prop) : EventFor{prop} {}
  Operation operation{};
  AE_OBJECT_REFLECT(AE_MMBR(operation))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, operation); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, operation); }
};

class CounterButton final : public NodeFor<CounterButton, ui::UiPushButton> {
  APPTRAVERSE_NAMED_OBJECT("guest_counter::CounterButton", CounterButton, ui::UiPushButton, 0)
 protected:
  CounterButton() = default;
 public:
  explicit CounterButton(ae::ObjProp prop) : NodeFor{prop} {}
  ae::ObjPtr<class Application> application;
  Operation operation{};
  AE_OBJECT_REFLECT(AE_MMBR(application), AE_MMBR(operation))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, application, operation); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, application, operation); }
  void HandlePushButtonClicked() override;
};

class Attach final : public EventFor<Application, Attach> {
  APPTRAVERSE_NAMED_OBJECT("guest_counter::Attach", Attach, Event, 0)
 protected:
  Attach() = default;
 public:
  explicit Attach(ae::ObjProp prop) : EventFor{prop} {}
  Counter::ptr counter;
  std::uint64_t leave_intent{};
  AE_OBJECT_REFLECT(AE_MMBR(counter), AE_MMBR(leave_intent))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, counter, leave_intent); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, counter, leave_intent); }
};

class RoomUpdate final : public EventFor<Application, RoomUpdate> {
  APPTRAVERSE_NAMED_OBJECT("guest_counter::RoomUpdate", RoomUpdate, Event, 0)
 protected:
  RoomUpdate() = default;
 public:
  explicit RoomUpdate(ae::ObjProp prop) : EventFor{prop} {}
  Status status{};
  std::string detail;
  AE_OBJECT_REFLECT(AE_MMBR(status), AE_MMBR(detail))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, status, detail); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, status, detail); }
};

struct Prefabs {
  Change::ptr change;
  Attach::ptr attach;
  AddSharedLinkEvent::ptr join;
  RemoveSharedLinkEvent::ptr leave;
  RoomUpdate::ptr status;
  AE_REFLECT_MEMBERS(change, attach, join, leave, status)
};

struct SharingControls {
  ui::UiTextControlPresenter::ptr address, status, identity;
  std::vector<ui::UiPushButtonPresenter::ptr> buttons;
  std::vector<ui::UiLocalizationString::ptr> messages;
  Counter::ptr retiring;
  std::uint64_t leave_intent{};
  AE_REFLECT_MEMBERS(address, status, identity, buttons, messages, retiring, leave_intent)
};

class Application final : public NodeFor<Application> {
  APPTRAVERSE_NAMED_OBJECT("guest_counter::Application", Application, Node, 0)
 protected:
  Application() = default;
 public:
  explicit Application(ae::ObjProp prop) : NodeFor{prop} {}
  Counter::ptr counter;
  Prefabs prefabs;
  ClientLocalState::ptr local_root;
  ui::UiDesktopWindow::ptr window;
  ui::UiTextControlPresenter::ptr display;
  std::vector<ui::UiPushButtonPresenter::ptr> buttons;
  ui::UiLocalizationString::ptr value_label;
  SharingControls sharing;
  std::function<void(Command, std::string)> request;
  AE_OBJECT_REFLECT(AE_MMBR(counter), AE_MMBR(prefabs),
                    AE_MMBR(local_root), AE_MMBR(window), AE_MMBR(display),
                    AE_MMBR(buttons), AE_MMBR(value_label), AE_MMBR(sharing))
  template<class D> void Load(ae::Version<0>, D& d) {
    d(base_, counter, prefabs, local_root, window, display, buttons, value_label, sharing);
  }
  template<class D> void Save(ae::Version<0>, D& d) const {
    d(base_, counter, prefabs, local_root, window, display, buttons, value_label, sharing);
  }
  void Prepare();
  void Apply(Attach const& event);
  void Apply(RoomUpdate const& event);
  void SwitchCounter(Counter::ptr next, std::uint64_t leave_intent = 0);
  void Request(Command command);
  void ChangeValue(Operation operation);
  void ConfigureSharing(bool hosting, bool accounts);
  void UpdateRoom(Status status, std::string detail = {});
  void ProjectValue();
  bool CommandAvailable(Command command) const;
  Counter::ptr ActiveRoom() const;
  Status status() const { return status_; }
 private:
  void ProjectRoom(std::string const& detail);
  bool hosting_{}, accounts_{};
  std::string device_uid_;
  Status status_{Status::disabled};
};

void RegisterModel();
Application::ptr BuildGraph(ae::Domain& domain);
}  // namespace guest_counter
