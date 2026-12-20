#pragma once

#include "apptraverse/client_local_state.h"
#include "apptraverse/event_for.h"
#include "apptraverse/node_for.h"

namespace apptraverse::chat::gui {

class ChatWindowModeEvent;

class ChatWindowModeState : public NodeFor<ChatWindowModeState, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatWindowModeState",
                           ChatWindowModeState, ClientLocalState, 0)
 protected:
  ChatWindowModeState() = default;

 public:
  explicit ChatWindowModeState(ae::ObjProp p) : NodeFor{p} {}

  bool maximized{};
  AE_OBJECT_REFLECT(AE_MMBR(maximized))

  template <class D>
  void Load(ae::Version<0>, D& d) { d(base_, maximized); }
  template <class D>
  void Save(ae::Version<0>, D& d) const { d(base_, maximized); }

  void BindPrefab(ae::ObjPtr<ChatWindowModeEvent> prefab);
  void Observe(bool value);
  void Apply(ChatWindowModeEvent const& event);

 private:
  ae::ObjPtr<ChatWindowModeEvent> prefab_;
};

class ChatWindowModeEvent : public EventFor<ChatWindowModeState, ChatWindowModeEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatWindowModeEvent",
                           ChatWindowModeEvent, Event, 0)
 protected:
  ChatWindowModeEvent() = default;

 public:
  explicit ChatWindowModeEvent(ae::ObjProp p) : EventFor{p} {}

  bool maximized{};
  AE_OBJECT_REFLECT(AE_MMBR(maximized))
};

inline ae::ObjId WindowModeStateId() { return ae::ObjId{9480}; }
inline ae::ObjId WindowModePrefabId() { return ae::ObjId{9481}; }

}  // namespace apptraverse::chat::gui
