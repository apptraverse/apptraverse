#include <optional>
#include "apptraverse/chat_session.h"
#include "apptraverse/push_protocol.h"
#include <iostream>
#include <cctype>

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <functional>
#include <limits>
#include <mutex>
#include <map>
#include <set>
#include <thread>
#include <utility>

#include "apptraverse/client_local_state.h"
#include "apptraverse/embedded_distilled_domain.h"
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_sync.h"
#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/object_serialization.h"
#if APPTRAVERSE_CHAT_DISTILLATION
#  include "apptraverse/chat_supply_export.h"
#  include "apptraverse/distill.h"
#  include "apptraverse/distilled_domain_export.h"
#else
#  ifndef APPTRAVERSE_CHAT_EMBEDDED_HEADER
#    error \
        "Prepare the chat supply with the Debug exporter and set APPTRAVERSE_CHAT_SUPPLY_HEADER"
#  endif
#  include APPTRAVERSE_CHAT_EMBEDDED_HEADER
#  include "../examples/shared_node_chat/generated/chat_local_events.h"
#endif
#include "aether-miscpp/serialization/binary_archive.h"

#ifdef RegisterClass
#  undef RegisterClass
#endif

namespace apptraverse::chat {
namespace {

constexpr ae::ObjId kApplicationId{0x7a000001};
constexpr ae::ObjId kReplicaLocalRoot{0x7a000002};
constexpr ae::ObjId kApplicationEventPrefabsId{0x7a000010};
constexpr ae::ObjId kAttachEventPrefabId{0x7a000011};
constexpr ae::ObjId kExpectEventPrefabId{0x7a000012};
constexpr ae::ObjId kIdentityEventPrefabId{0x7a000013};
constexpr ae::ObjId kJoinEventPrefabId{0x7a000014};
constexpr ae::ObjId kTextEventPrefabId{0x7a000015};
constexpr ae::ObjId kAppendTextEventPrefabId{0x7a000016};
constexpr ae::ObjId kRemoveParticipantEventPrefabId{0x7a000017};
constexpr auto kChatCheckpointInterval = std::chrono::minutes{1};
constexpr std::array kApplicationPrefabIds{
    kApplicationEventPrefabsId, kAttachEventPrefabId, kExpectEventPrefabId,
    kIdentityEventPrefabId, kJoinEventPrefabId, kTextEventPrefabId,
    kAppendTextEventPrefabId, kRemoveParticipantEventPrefabId};

std::uint64_t MonotonicMicros() {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count());
}

std::string Trim(std::string value) {
  auto const whitespace = [](unsigned char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
  };
  auto begin = std::find_if_not(value.begin(), value.end(), whitespace);
  auto end = std::find_if_not(value.rbegin(), value.rend(), whitespace).base();
  return begin < end ? std::string{begin, end} : std::string{};
}

class Participant : public NodeFor<Participant> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::Participant", Participant, Node,
                           0)
 protected:
  Participant() = default;

 public:
  explicit Participant(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(name), AE_MMBR(link))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, name, link);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, name, link);
  }
  std::string name;
  SharedLinkDescriptor::ptr link;
};

struct ChatMessage {
  std::string author_name;
  std::string text;
  std::string id, author_uid;
  AE_REFLECT_MEMBERS(author_name, text, id, author_uid)
};

class TextEvent;
class JoinEvent;
class Room : public NodeFor<Room, SharedNode> {
#ifdef APPTRAVERSE_CHAT_ROOM_LAYER_V1
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::Room", Room, SharedNode, 1)
#else
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::Room", Room, SharedNode, 0)
#endif
 protected:
  Room() = default;

 public:
  explicit Room(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(host_uid), AE_MMBR(participants), AE_MMBR(messages), AE_MMBR(message_times))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, host_uid, participants, messages, message_times);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, host_uid, participants, messages, message_times);
  }
#ifdef APPTRAVERSE_CHAT_ROOM_LAYER_V1
  template <typename Dnv>
  void Load(ae::Version<1>, Dnv& d) { d(base_, last_recorded_message); }
  template <typename Dnv>
  void Save(ae::Version<1>, Dnv& d) const { d(base_, last_recorded_message); }

  std::string last_recorded_message;
#endif
  bool CanApply(TextEvent const&) const;
  bool CanApply(JoinEvent const&) const;
  void Apply(TextEvent const&);
  void Apply(JoinEvent const&);
  void RecordText(Participant::ptr const& author, std::string const& text,
                  ae::ObjId event_id);
  std::string host_uid;
  std::vector<Participant::ptr> participants;
  std::vector<ChatMessage> messages;
  std::map<std::string,std::uint64_t> message_times;
};

class HostedRoom : public NodeFor<HostedRoom, Room> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::HostedRoom", HostedRoom, Room, 0)
 protected:
  HostedRoom() = default;

 public:
  explicit HostedRoom(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(replica_uid))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) { d(base_, replica_uid); }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const { d(base_, replica_uid); }

  std::string replica_uid;
};

std::string_view HostedReplica(Room const& room) {
  return room.GetClassId() == HostedRoom::kClassId
      ? static_cast<HostedRoom const&>(room).replica_uid
      : std::string_view{};
}

class TextEvent : public EventFor<Room, TextEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::TextEvent", TextEvent, Event, 0)
 protected:
  TextEvent() = default;

 public:
  explicit TextEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(author), AE_MMBR(text))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, author, text);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, author, text);
  }
  Participant::ptr author;
  std::string text;
};

class JoinEvent : public EventFor<Room, JoinEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::JoinEvent", JoinEvent, Event, 0)
 protected:
  JoinEvent() = default;

 public:
  explicit JoinEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(person))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, person);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, person);
  }
  Participant::ptr person;
};

bool Room::CanApply(TextEvent const& event) const {
  return !event.text.empty() && event.author.is_valid() &&
         std::any_of(participants.begin(), participants.end(),
                     [&](auto const& person) {
                       return person.id() == event.author.id();
                     });
}
bool Room::CanApply(JoinEvent const& event) const {
  return event.person.is_valid() && event.person->link.is_valid() &&
         !event.person->name.empty() &&
         std::none_of(links.begin(), links.end(), [&](auto const& link) {
           return link->endpoint_uid == event.person->link->endpoint_uid;
         });
}
void Room::Apply(TextEvent const& event) {
  RecordText(event.author, event.text, event.obj_id);
}
void Room::RecordText(Participant::ptr const& author, std::string const& text,
                      ae::ObjId event_id) {
  auto const& author_uid = author->link->endpoint_uid;
  messages.push_back({author->name, text,
                      author_uid + ":" + std::to_string(event_id.id()),
                      author_uid});
#ifdef APPTRAVERSE_CHAT_ROOM_LAYER_V1
  last_recorded_message = messages.back().id;
#endif
  // Read the retained event record while it is being applied, including replay.
  // Persist the timestamp in materialized state before the journal is compacted.
  auto record=std::find_if(journal.begin(),journal.end(),[&](auto const& entry) {
    return entry.event.id() == event_id;
  });
  if(record!=journal.end()) message_times[messages.back().id]=record->order.timestamp_us;
  NoteMaterializedChange();
}
void Room::Apply(JoinEvent const& event) {
  participants.push_back(event.person);
  links.push_back(event.person->link);
  NoteMaterializedChange();
}

class AppendTextEvent;
class RemoveParticipantEvent;

class TextRoom : public NodeFor<TextRoom, Room> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::TextRoom", TextRoom, Room, 0)
 protected:
  TextRoom() = default;

 public:
  explicit TextRoom(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(text))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) { d(base_, text); }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const { d(base_, text); }

  using Room::Apply;
  using Room::CanApply;
  bool CanApply(AppendTextEvent const&) const;
  void Apply(AppendTextEvent const&);
  bool CanApply(RemoveParticipantEvent const&) const;
  void Apply(RemoveParticipantEvent const&);

  std::string text;
};

class AppendTextEvent : public EventFor<TextRoom, AppendTextEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::AppendTextEvent", AppendTextEvent, Event, 0)
 protected:
  AppendTextEvent() = default;

 public:
  explicit AppendTextEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(line))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) { d(base_, line); }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const { d(base_, line); }

  std::string line;
};

class RemoveParticipantEvent : public EventFor<TextRoom, RemoveParticipantEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::RemoveParticipantEvent",
                           RemoveParticipantEvent, Event, 0)
 protected:
  RemoveParticipantEvent() = default;

 public:
  explicit RemoveParticipantEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(uid))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) { d(base_, uid); }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const { d(base_, uid); }

  std::string uid;
};

bool TextRoom::CanApply(AppendTextEvent const& event) const {
  return !participants.empty() && event.line.size() <= 8192;
}

void TextRoom::Apply(AppendTextEvent const& event) {
  text += event.line;
  text += '\n';
  RecordText(participants.front(), event.line, event.obj_id);
}

bool TextRoom::CanApply(RemoveParticipantEvent const& event) const {
  return event.uid != host_uid &&
         std::any_of(links.begin(), links.end(), [&](auto const& link) {
           return link->endpoint_uid == event.uid;
         });
}

void TextRoom::Apply(RemoveParticipantEvent const& event) {
  std::erase_if(participants, [&](auto const& person) {
    return person->link->endpoint_uid == event.uid;
  });
  std::erase_if(links, [&](auto const& link) {
    return link->endpoint_uid == event.uid;
  });
  NoteMaterializedChange();
}

class AttachEvent;
class ExpectEvent;
class IdentityEvent;
class ApplicationEventPrefabs;
class Application : public NodeFor<Application> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::Application", Application, Node,
                           0)
 protected:
  Application() = default;

 public:
  explicit Application(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(endpoint), AE_MMBR(name), AE_MMBR(room),
                    AE_MMBR(expected), AE_MMBR(source))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, endpoint, name, room, expected, source);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, endpoint, name, room, expected, source);
  }
  bool BindEventPrefabs();
  bool BindRoomOrigins(SharedSyncRuntime& sync, ae::RamDomainStorage const& backing) const;
  template <class T>
  typename T::ptr NewRoomEvent(ae::ObjPtr<T> ApplicationEventPrefabs::*member,
                               std::optional<ae::ObjId> restored_id = std::nullopt);
  void Attach(SharedNode::ptr value);
  void Expect(ae::ObjId id, std::string uid);
  void Identify(std::string endpoint_value, std::string name_value);
  void Apply(AttachEvent const&);
  void Apply(ExpectEvent const&);
  void Apply(IdentityEvent const&);
  std::string endpoint;
  std::string name;
  SharedNode::ptr room;
  ae::ObjId expected;
  std::string source;

 private:
  ae::ObjPtr<ApplicationEventPrefabs> event_prefabs_;
};

class AttachEvent : public EventFor<Application, AttachEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::AttachEvent", AttachEvent, Event,
                           0)
 protected:
  AttachEvent() = default;

 public:
  explicit AttachEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(room))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, room);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, room);
  }
  SharedNode::ptr room;
};

class IdentityEvent : public EventFor<Application, IdentityEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::IdentityEvent", IdentityEvent,
                           Event, 0)
 protected:
  IdentityEvent() = default;

 public:
  explicit IdentityEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(endpoint), AE_MMBR(name))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, endpoint, name);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, endpoint, name);
  }
  std::string endpoint, name;
};
class ExpectEvent : public EventFor<Application, ExpectEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::ExpectEvent", ExpectEvent, Event,
                           0)
 protected:
  ExpectEvent() = default;

 public:
  explicit ExpectEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(expected), AE_MMBR(source))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, expected, source);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, expected, source);
  }
  ae::ObjId expected;
  std::string source;
};

class ApplicationEventPrefabs : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::ApplicationEventPrefabs",
                           ApplicationEventPrefabs, ae::Obj, 0)
 protected:
  ApplicationEventPrefabs() = default;

 public:
  explicit ApplicationEventPrefabs(ae::ObjProp prop) : Obj{prop} {}
  AttachEvent::ptr attach;
  ExpectEvent::ptr expect;
  IdentityEvent::ptr identity;
  JoinEvent::ptr join;
  TextEvent::ptr message;
  AppendTextEvent::ptr append;
  RemoveParticipantEvent::ptr remove;
  AE_OBJECT_REFLECT(AE_MMBR(attach), AE_MMBR(expect), AE_MMBR(identity),
                    AE_MMBR(join), AE_MMBR(message), AE_MMBR(append), AE_MMBR(remove))
};

template <class T>
typename T::ptr CloneApplicationEvent(ae::Domain& domain, ae::ObjPtr<T> source,
                                      std::optional<ae::ObjId> restored_id = std::nullopt) {
  auto prefab = source.Load();
  if (!prefab) {
    WriteFatalStderr("cannot load the authored ChatSession event prefab\n");
    std::abort();
  }
  auto result = CloneCanonicalRoot(domain, *prefab, domain,
      {.stable_origin = source.id(), .stable_prefab_ids = {source.id()}, .new_root_id = restored_id});
  if (!result) {
    if (restored_id) return {};
    WriteFatalStderr("cannot clone the ChatSession event prefab\n");
    std::abort();
  }
  return typename T::ptr{result.root};
}

bool Application::BindEventPrefabs() {
  event_prefabs_ = ApplicationEventPrefabs::ptr::Declare(
      ae::CreateWith{*domain}.with_id(kApplicationEventPrefabsId));
  return event_prefabs_.Load() && event_prefabs_->attach.id() == kAttachEventPrefabId &&
         event_prefabs_->expect.id() == kExpectEventPrefabId &&
         event_prefabs_->identity.id() == kIdentityEventPrefabId &&
         event_prefabs_->join.id() == kJoinEventPrefabId &&
         event_prefabs_->message.id() == kTextEventPrefabId &&
         event_prefabs_->append.id() == kAppendTextEventPrefabId &&
         event_prefabs_->remove.id() == kRemoveParticipantEventPrefabId;
}

bool Application::BindRoomOrigins(SharedSyncRuntime& sync,
                                    ae::RamDomainStorage const& backing) const {
  return sync.BindEventPrefab(event_prefabs_->join, backing) &&
         sync.BindEventPrefab(event_prefabs_->message, backing) &&
         sync.BindEventPrefab(event_prefabs_->append, backing) &&
         sync.BindEventPrefab(event_prefabs_->remove, backing);
}

template <class T>
typename T::ptr Application::NewRoomEvent(
    ae::ObjPtr<T> ApplicationEventPrefabs::*member, std::optional<ae::ObjId> restored_id) {
  return CloneApplicationEvent(*domain, (*event_prefabs_).*member, restored_id);
}

void Application::Attach(SharedNode::ptr value) {
  auto event = CloneApplicationEvent(*domain, event_prefabs_->attach);
  event->room = std::move(value);
  Commit(std::move(event));
}
void Application::Expect(ae::ObjId id, std::string uid) {
  auto event = CloneApplicationEvent(*domain, event_prefabs_->expect);
  event->expected = id;
  event->source = std::move(uid);
  Commit(std::move(event));
}
void Application::Identify(std::string endpoint_value, std::string name_value) {
  auto event = CloneApplicationEvent(*domain, event_prefabs_->identity);
  event->endpoint = std::move(endpoint_value);
  event->name = std::move(name_value);
  Commit(std::move(event));
}
void Application::Apply(AttachEvent const& event) {
  room = event.room;
  expected = {};
  source.clear();
  NoteMaterializedChange();
}
void Application::Apply(ExpectEvent const& event) {
  expected = event.expected;
  source = event.source;
  NoteMaterializedChange();
}
void Application::Apply(IdentityEvent const& event) {
  endpoint = event.endpoint;
  name = event.name;
  NoteMaterializedChange();
}
APPTRAVERSE_REGISTER(Participant);
APPTRAVERSE_REGISTER(Room);
APPTRAVERSE_REGISTER(HostedRoom);
APPTRAVERSE_REGISTER(TextRoom);
APPTRAVERSE_REGISTER(AppendTextEvent);
APPTRAVERSE_REGISTER(RemoveParticipantEvent);
APPTRAVERSE_REGISTER(TextEvent);
APPTRAVERSE_REGISTER(JoinEvent);
APPTRAVERSE_REGISTER(Application);
APPTRAVERSE_REGISTER(AttachEvent);
APPTRAVERSE_REGISTER(ExpectEvent);
APPTRAVERSE_REGISTER(IdentityEvent);
APPTRAVERSE_REGISTER(ApplicationEventPrefabs);

#if APPTRAVERSE_CHAT_DISTILLATION
void AuthorApplicationEventPrefabs(ae::RamDomainStorage& backing) {
  EnsureClientLocalStateRegistration();
  ae::Domain author{backing};
  auto local = ClientLocalState::ptr::Create(
      ae::CreateWith{author}.with_id(kReplicaLocalRoot));
  SaveDistilledRoot(*local);
  auto prefabs = ApplicationEventPrefabs::ptr::Create(
      ae::CreateWith{author}.with_id(kApplicationEventPrefabsId));
  prefabs->attach = AttachEvent::ptr::Create(ae::CreateWith{author}.with_id(kAttachEventPrefabId));
  prefabs->expect = ExpectEvent::ptr::Create(ae::CreateWith{author}.with_id(kExpectEventPrefabId));
  prefabs->identity = IdentityEvent::ptr::Create(ae::CreateWith{author}.with_id(kIdentityEventPrefabId));
  prefabs->attach->room = {};
  prefabs->expect->expected = {};
  prefabs->expect->source.clear();
  prefabs->identity->endpoint.clear();
  prefabs->identity->name.clear();
  prefabs->join = JoinEvent::ptr::Create(ae::CreateWith{author}.with_id(kJoinEventPrefabId));
  prefabs->message = TextEvent::ptr::Create(ae::CreateWith{author}.with_id(kTextEventPrefabId));
  prefabs->append = AppendTextEvent::ptr::Create(ae::CreateWith{author}.with_id(kAppendTextEventPrefabId));
  prefabs->remove = RemoveParticipantEvent::ptr::Create(ae::CreateWith{author}.with_id(kRemoveParticipantEventPrefabId));
  prefabs->join->person = {};
  prefabs->message->author = {};
  prefabs->message->text.clear();
  prefabs->append->line.clear();
  prefabs->remove->uid.clear();

  auto save_prefab = [](auto& source) {
    source->SetObjectScope({{}, {}, true});
    source.SetFlags(source.flags() | ae::ObjFlags::kUnloadedByDefault);
    SaveDistilledRoot(*source);
  };
  save_prefab(prefabs->attach);
  save_prefab(prefabs->expect);
  save_prefab(prefabs->identity);
  save_prefab(prefabs->join);
  save_prefab(prefabs->message);
  save_prefab(prefabs->append);
  save_prefab(prefabs->remove);
  prefabs->SetObjectScope({{}, {}, true});
  SaveDistilledRoot(*prefabs);
}
#endif

Participant::ptr MakeParticipant(ae::Domain& domain, std::string uid,
                                 std::string name) {
  auto descriptor = SharedLinkDescriptor::ptr::Create(ae::CreateWith{domain});
  descriptor->endpoint_uid = std::move(uid);
  InitializeRuntimeNode(*descriptor);
  auto person = Participant::ptr::Create(ae::CreateWith{domain});
  person->name = std::move(name);
  person->link = descriptor;
  InitializeRuntimeNode(*person);
  return person;
}

enum class ChatFrameKind : std::uint8_t {
  Sync = 1, JoinRequest = 2, ResolveRequest = 3, ResolveReply = 4,
  LeaveRequest = 5, LeaveReply = 6
};
// Application routing, not an alternative graph format: both this frame and
// the enclosed SharedNode messages use the SDK's ordinary BinaryArchive.
struct ChatFrame {
  std::uint16_t version{2};
  ChatFrameKind kind{ChatFrameKind::Sync};
  ae::ObjId room;
  std::string name;
  ae::ObjId join_request;
  std::vector<std::uint8_t> bytes;
  AE_REFLECT_MEMBERS(version, kind, room, name, join_request, bytes)
};
bool EncodeFrame(ChatFrame const& frame, std::vector<std::uint8_t>& bytes) {
  ae::seri::BinaryVectorBuffer buffer{bytes};
  ae::seri::BinaryArchive archive{buffer};
  return archive.Save(frame).IsOk();
}
bool DecodeFrame(std::vector<std::uint8_t> const& bytes, ChatFrame& frame) {
  auto copy = bytes;
  ae::seri::BinaryVectorBuffer buffer{copy};
  ae::seri::BinaryArchive archive{buffer};
  return archive.Load(frame).IsOk() &&
         archive.buffer().read_position() == copy.size() &&
         frame.version == 2 &&
         ((frame.kind == ChatFrameKind::Sync && !frame.bytes.empty() &&
           frame.name.empty()) ||
          (frame.kind == ChatFrameKind::JoinRequest && frame.room.is_valid() &&
           !frame.name.empty() && frame.name.size() <= 256 && frame.join_request.is_valid() &&
           frame.bytes.empty()) ||
          (frame.kind == ChatFrameKind::ResolveRequest &&
           !frame.room.is_valid() && frame.name.empty() && frame.bytes.empty()) ||
          (frame.kind == ChatFrameKind::ResolveReply &&
           frame.room.is_valid() && frame.name.empty() && frame.bytes.empty()) ||
          ((frame.kind == ChatFrameKind::LeaveRequest ||
            frame.kind == ChatFrameKind::LeaveReply) &&
           frame.room.is_valid() && frame.join_request.is_valid() &&
           frame.name.empty() && frame.bytes.empty()));
}

class ChatLink final : public IByteLink {
 public:
  using Join = std::function<void(std::string const&, ae::ObjId, std::string, ae::ObjId)>;
  using Resolve = std::function<void(std::string const&, ae::ObjId)>;
  using Leave = std::function<void(std::string const&, ae::ObjId, ae::ObjId, bool)>;
  using Accept = std::function<bool(std::string const&, std::vector<std::uint8_t> const&)>;
  ChatLink(IByteLink& native, Join on_join, Resolve on_resolve,
           Leave on_leave, Accept accept)
      : native_{native}, on_join_{std::move(on_join)},
        on_resolve_{std::move(on_resolve)}, on_leave_{std::move(on_leave)},
        accept_{std::move(accept)} {
    native_.SetReceiver([this](auto const& source, auto const& bytes) {
      ChatFrame frame;
      if (!DecodeFrame(bytes, frame)) {
        return;
      }
      if (frame.kind == ChatFrameKind::JoinRequest) {
        on_join_(source, frame.room, std::move(frame.name), frame.join_request);
      } else if (frame.kind == ChatFrameKind::ResolveRequest ||
                 frame.kind == ChatFrameKind::ResolveReply) {
        on_resolve_(source, frame.room);
      } else if (frame.kind == ChatFrameKind::LeaveRequest ||
                 frame.kind == ChatFrameKind::LeaveReply) {
        on_leave_(source, frame.room, frame.join_request,
                  frame.kind == ChatFrameKind::LeaveReply);
      } else if (receiver_ && accept_(source, frame.bytes)) {
        receiver_(source, frame.bytes);
      }
    });
  }
  ~ChatLink() override { native_.SetReceiver({}); }
  void SetReceiver(Receiver receiver) override {
    receiver_ = std::move(receiver);
  }
  bool Send(std::string const& destination,
            std::vector<std::uint8_t> const& bytes) override {
    ChatFrame frame;
    frame.bytes = bytes;
    std::vector<std::uint8_t> encoded;
    return EncodeFrame(frame, encoded) && native_.Send(destination, encoded);
  }
  bool SendIdentified(std::string const& destination, std::string const& identity,
                      std::vector<std::uint8_t> const& bytes) override {
    ChatFrame frame; frame.bytes = bytes;
    std::vector<std::uint8_t> encoded;
    return EncodeFrame(frame, encoded) && native_.SendIdentified(destination, identity, encoded);
  }
  void ForgetIdentified(std::string const& destination,
                        std::string const& identity) override {
    native_.ForgetIdentified(destination, identity);
  }
  bool SendTransient(std::string const& destination,
                     std::vector<std::uint8_t> const& bytes) override {
    ChatFrame frame; frame.bytes = bytes;
    std::vector<std::uint8_t> encoded;
    return EncodeFrame(frame, encoded) && native_.SendTransient(destination, encoded);
  }
  LinkAvailability Availability(std::string const& peer) const override {
    return native_.Availability(peer);
  }
  bool RequestJoin(std::string const& host, ae::ObjId room,
                   std::string const& name, ae::ObjId request) {
    ChatFrame frame;
    frame.kind = ChatFrameKind::JoinRequest;
    frame.room = room;
    frame.name = name;
    frame.join_request = request;
    std::vector<std::uint8_t> encoded;
    return EncodeFrame(frame, encoded) && native_.Send(host, encoded);
  }
  bool ResolveRoom(std::string const& peer, ae::ObjId room = {}) {
    ChatFrame frame;
    frame.kind = room.is_valid() ? ChatFrameKind::ResolveReply
                                : ChatFrameKind::ResolveRequest;
    frame.room = room;
    std::vector<std::uint8_t> encoded;
    return EncodeFrame(frame, encoded) && native_.Send(peer, encoded);
  }

  bool LeaveRoom(std::string const& peer, ae::ObjId room,
                 ae::ObjId membership, bool reply) {
    ChatFrame frame;
    frame.kind = reply ? ChatFrameKind::LeaveReply : ChatFrameKind::LeaveRequest;
    frame.room = room;
    frame.join_request = membership;
    std::vector<std::uint8_t> encoded;
    return EncodeFrame(frame, encoded) && native_.Send(peer, encoded);
  }

 private:
  IByteLink& native_;
  Join on_join_;
  Resolve on_resolve_;
  Leave on_leave_;
  Accept accept_;
  Receiver receiver_;
};

}  // namespace

struct ChatSession::Impl {
  bool shared_text{};
  bool managed_room_relay{};
  std::string managed_room_replica;
  bool text_view_attached{};
  std::map<std::string, std::optional<std::int64_t>> text_received;
  std::function<void(bool)> leaving;
  std::uint64_t next_leave_request{};
  ae::ObjId leaving_membership;
  std::map<std::string, std::pair<ae::ObjId, ae::ObjId>> leave_replies;

  std::uint32_t RoomClass() const {
    return shared_text ? TextRoom::kClassId : Room::kClassId;
  }

  bool RoomRelays(Room const& room,
                  std::optional<std::string_view> endpoint = std::nullopt) const {
    auto const replica = HostedReplica(room);
    if (replica.empty() && !managed_room_relay) return false;
    return !endpoint || *endpoint == room.host_uid ||
        (!replica.empty() && *endpoint == replica);
  }

  std::string push_service, push_token;
  std::string registered_token;
  std::uint8_t push_registration_method{1};
  std::uint64_t push_request{1}, registration_request{}, next_registration{};
  push::Reader push_reader;
  // A short burst must not lose every request after the transport's single
  // occupied frame. This is only an in-memory queue; accepted writes are not
  // retried, because v1 Notify has no deduplication contract.
  std::deque<push::Packet> push_notifications;
  int push_notify_status{-1};
  std::uint64_t push_notify_request{};
  void ServicePush(std::uint64_t now) {
    if(push_service.empty()||!native)return;
    if(!push_token.empty()&&registered_token!=push_token&&now>=next_registration){
      if(!registration_request)registration_request=push_request++;
      if(native->Send(push_service,push::Encode({push_registration_method,registration_request,push_token})))
        next_registration=now+5000000;
    }
    if(!push_notifications.empty()&&native->Send(push_service,push::Encode(push_notifications.front())))
      push_notifications.pop_front();
  }
  void NotifyPush() {
    auto* room=CurrentRoom(); if(!room||push_service.empty()||!native)return;
    for(auto const& peer:room->participants) {
      auto const& uid=peer->link->endpoint_uid;
      if(uid==native->EndpointId())continue;
      if(push_notifications.size()>=64){
        std::cerr<<"Push request not queued (64 pending requests)\n";
        continue;
      }
      push_notifications.push_back({2,push_request++,uid});
    }
  }

  Impl(std::filesystem::path value, std::string user_name, Changed changed,
       PrepareProfile prepare, FlushProfile flush, AdaptersFactory adapters)
      : profile{value.empty() ? std::filesystem::path{} : std::filesystem::absolute(value)},
        name{Trim(std::move(user_name))},
        on_changed{std::move(changed)},
        prepare_profile{std::move(prepare)},
        flush_profile{std::move(flush)},
        adapters_factory{std::move(adapters)},
        proxy{[this](ModelObjectProxy::ModelWork work) {
          Enqueue(std::move(work), {});
        }} {
    if (name.empty()) {
      name = "User";
    }
    view.status_code = status;
    view.status = ChatStatusText(status);
  }

  std::filesystem::path profile;
  std::filesystem::path replica_store;
  std::optional<std::vector<std::uint8_t>> replica_state;
  std::optional<SharedSyncCheckpointPolicy> checkpoint_policy;
  std::string name;
  Changed on_changed;
  PrepareProfile prepare_profile;
  FlushProfile flush_profile;
  AdaptersFactory adapters_factory;
  std::mutex network_mutex;
  NetworkObservation pending_network;
  mutable std::mutex view_mutex;
  ChatView view;
  std::mutex lifecycle_mutex;
  std::mutex command_mutex;
  struct Command {
    ModelObjectProxy::ModelWork work;
    std::function<void()> rejected;
  };
  bool accepting_commands{false};  // protected by command_mutex
  std::deque<Command> commands;
  ModelObjectProxy proxy;
  std::atomic<bool> stop_requested{true};
  std::thread thread;

  // Everything below is owned and accessed exclusively by the model thread.
  std::unique_ptr<ConnectionRuntime> connection;
  SessionObservation last_connection;
  struct PeerPaths {
    bool tcp{false};
    bool udp{false};
    std::vector<std::pair<std::string, ConnectionRoute>> routes;
    bool operator==(PeerPaths const&) const = default;
  };
  PeerPaths last_peer_paths;
  bool failed{false};
  bool finished{false};

  bool view_dirty{true};
  ChatStatus status{ChatStatus::Starting};
  std::string resolving_host;
  std::map<std::string, ae::ObjId> room_replies;
  ae::RamDomainStorage storage;
  ae::RamDomainStorage local_storage;
  ae::RamDomainStorage backing;
  std::unique_ptr<ClientLocalDomainStorage> replica_storage;
  std::unique_ptr<OverlayDomainStorage> model_storage;
  std::unique_ptr<ae::Domain> domain;
  Application::ptr app;
  IConnectionTransport* native{nullptr};
  std::unique_ptr<ChatLink> link;
  std::unique_ptr<SharedSyncRuntime> sync;
  ae::ObjId resume_node;
  std::set<std::string> resumed_peers;
  std::uint64_t next_join_request{0};
  std::uint64_t next_progress{0};
  std::map<std::string, std::uint64_t> local_message_start_us;
  std::map<std::string, std::uint64_t> local_message_ack_elapsed_us;
  std::uint64_t current_monotonic_us{0};

  bool WatchPeer(std::string const& endpoint){
    if(!native->WatchPeer(endpoint))return false;
    connection->WatchPresence({PresenceScope::Endpoint,endpoint});return true;
  }

  Room* CurrentRoom() const {
    if (!app.is_valid() || !app->room.is_valid()) {
      return nullptr;
    }
    auto held = domain->Find(app->room.id());
    if (!held || (held->GetClassId() != RoomClass() &&
                  (shared_text || held->GetClassId() != HostedRoom::kClassId))) {
      return nullptr;
    }
    return held.as<Room>();
  }

  void Observe(Node& node) {
    node.BindMaterializedChangeNotifier(this, [](void* ctx, Node&) {
      static_cast<Impl*>(ctx)->view_dirty = true;
    });
  }

  ae::ObjId joining_request;
  std::map<std::string,std::set<ae::ObjId>> seen_join_requests;

  bool UsesPartitionedReplica() const {
    return shared_text || replica_state.has_value() || !replica_store.empty();
  }

  std::filesystem::path ReplicaCheckpoint() const {
    return replica_store / "local" / (shared_text ? "checkpoint" : "chat-checkpoint");
  }

  void ResumePeers(Room const& room) {
    if (!checkpoint_policy) return;
    if (resume_node != room.obj_id) {
      resume_node = room.obj_id;
      resumed_peers.clear();
    }
    std::erase_if(resumed_peers, [&](auto const& endpoint) {
      return link->Availability(endpoint) == LinkAvailability::Offline ||
          std::ranges::none_of(room.links, [&](auto const& peer) {
            return peer->endpoint_uid == endpoint;
          });
    });
    for (auto const& peer : room.links) {
      auto const& endpoint = peer->endpoint_uid;
      if (endpoint == native->EndpointId() || link->Availability(endpoint) == LinkAvailability::Offline)
        continue;
      if (!resumed_peers.contains(endpoint) && sync->RequestResume(room.obj_id, endpoint))
        resumed_peers.insert(endpoint);
    }
  }

  bool HasUnsupportedReplica() const {
    if (replica_store.empty()) return false;
    std::error_code error;
    if (std::filesystem::exists(replica_store / "user.bin", error) || error) return true;
    return !shared_text &&
        (std::filesystem::exists(replica_store / "local" / "checkpoint" / "user.bin", error) ||
         error);
  }

  bool OpenReplicaStorage() {
    ae::RamDomainStorage checkpoint;
    if (replica_state) {
      if (!replica_state->empty() && !DeserializeUserStorage(checkpoint, *replica_state)) return false;
    } else if (!replica_store.empty() && !LoadUserStorageFile(checkpoint, ReplicaCheckpoint())) {
      return false;
    }
    if (!shared_text) {
      if (checkpoint.object_scopes.size() != checkpoint.state.size()) return false;
      if (checkpoint.state.empty()) {
        if (replica_state) {
          if (!replica_state->empty()) return false;
        } else {
          std::error_code error;
          if (std::filesystem::exists(ReplicaCheckpoint() / "user.bin", error) || error)
            return false;
        }
      }
    }
    for (auto& [id, layers] : checkpoint.state) {
      auto const scope = checkpoint.ReadObjectScope(id);
      if (!scope || !scope->root_id.is_valid() || scope->is_constant) return false;
      if (!shared_text && (!layers || scope->parent_root_id.is_valid() || id == kReplicaLocalRoot))
        return false;
      auto& owner = scope->root_id == kReplicaLocalRoot ? local_storage : storage;
      owner.state.emplace(id, std::move(layers));
      owner.object_scopes.emplace(id, *scope);
    }
    if (!checkpoint.state.empty() && !local_storage.state.contains(kApplicationId))
      return false;

    EnsureClientLocalStateRegistration();
    auto const roots = CollectClientLocalRoots(backing);
    if (!roots.contains(kReplicaLocalRoot)) return false;
    replica_storage = std::make_unique<ClientLocalDomainStorage>(
        storage, local_storage, backing, roots);
    return true;
  }

  bool RestoreReplicaDelivery() {
    auto* room = CurrentRoom();
    if (!room) return !app->room.is_valid() && storage.state.empty();
    ae::DomainGraph graph{domain.get()};
    LocalPtr<SharedNodeLocalState> delivery;
    for (auto const& [id, layers] : local_storage.state) {
      if (!layers || !layers->contains(SharedNodeLocalState::kClassId)) continue;
      auto candidate = graph.LoadRoot(id);
      if (!candidate || candidate->GetClassId() != SharedNodeLocalState::kClassId)
        return false;
      // A native historical base has the same class as its live owner,
      // but has no base of its own.
      if (!candidate.as<SharedNodeLocalState>()->base.is_valid()) continue;
      if (delivery.is_valid()) {
        std::cerr << (shared_text ? "SharedText" : "ChatSession")
                  << " LOCAL has multiple live delivery roots\n";
        return false;
      }
      delivery = SharedNodeLocalState::ptr{domain.get(), id, {}, candidate};
    }
    if (!delivery.is_valid()) {
      std::cerr << (shared_text
                        ? "SharedText LOCAL is missing the document delivery root\n"
                        : "ChatSession LOCAL is missing the room delivery root\n");
      return false;
    }
    room->local_state = std::move(delivery);
    return true;
  }

  bool ValidateRoomCheckpoint(SharedNode const& room) const {
    SharedGraphSnapshot snapshot;
    if (!CaptureSharedGraph(room, snapshot) || !sync->ValidateBoundGraph(snapshot)) {
      WriteFatalStderr("ChatSession checkpoint room does not match the S0 Event supply\n");
      return false;
    }
    if (!shared_text && (replica_state || !replica_store.empty())) {
      if (storage.state.size() != snapshot.layers.size()) return false;
      for (auto const& [id, scope] : storage.object_scopes) {
        if (scope.root_id != room.obj_id || !snapshot.layers.contains(id)) return false;
      }
    }
    auto matches_supply = [&](SharedPendingPacket const& packet) {
      SharedSyncMessage message;
      if (!DeserializeSharedSyncMessage(packet.bytes, message)) return false;
      if (message.kind != SharedSyncKind::Event && message.kind != SharedSyncKind::InitialState) {
        return true;
      }
      return sync->ValidateBoundGraph(message.graph);
    };
    auto const& delivery = *room.local_state;
    if (!std::all_of(delivery.local_frames.begin(), delivery.local_frames.end(), matches_supply)) {
      WriteFatalStderr("ChatSession checkpoint has a frozen Event from a different S0 supply\n");
      return false;
    }
    for (auto const& peer : delivery.peers) {
      auto packets = peer->pending_packets;
      for (auto const& packet : packets) {
        if (matches_supply(packet)) continue;
        auto const* stamp = delivery.FindStreamEvent(packet.event_id);
        SharedSyncMessage rejected;
        if (!DeserializeSharedSyncMessage(packet.bytes, rejected)) return false;
        auto const layer = rejected.graph.layers.find(rejected.graph.root_id);
        if (!shared_text && replica_state &&
            RoomRelays(static_cast<Room const&>(room), native->EndpointId()) &&
            stamp && packet.stamp == *stamp &&
            stamp->timestamp_us <= delivery.checkpoint_us &&
            layer != rejected.graph.layers.end() && layer->second &&
            layer->second->contains(TextEvent::kClassId) &&
            !packet.initial && !packet.coverage_notice && !packet.progress) {
          peer->CompletePacket(packet.packet_id);
          continue;
        }
        WriteFatalStderr("ChatSession checkpoint has a pending packet from a different S0 supply\n");
        return false;
      }
    }
    return true;
  }

  bool CommitPartitionedReplica(ae::RamDomainStorage snapshot) {
    ae::RamDomainStorage user;
    ae::RamDomainStorage local;
    auto* room = CurrentRoom();
    if (room) {
      SharedGraphSnapshot portable;
      // Use the existing native graph projection which excludes LocalPtr
      // edges. The delivery ledger is saved independently from that graph.
      if (!CaptureSharedGraph(*room, portable)) return false;
      user.state = std::move(portable.layers);
      for (auto const& [id, layers] : user.state) {
        (void)layers;
        user.object_scopes.emplace(id, ae::ObjectScope{room->obj_id, {}, false});
      }
    }
    for (auto& [id, layers] : snapshot.state) {
      if (user.state.contains(id)) continue;
      ae::ObjectScope const scope{kReplicaLocalRoot, {}, false};
      local.state.emplace(id, std::move(layers));
      local.object_scopes.emplace(id, scope);
      if (auto object = domain->Find(id)) object->SetObjectScope(scope);
    }
    if (!shared_text &&
        (!local.state.contains(kApplicationId) ||
         (room && !local.state.contains(room->local_state.id())))) return false;

    // Both ownership sets share one native checkpoint. The managed host
    // commits the staged bytes before releasing this worker's acknowledgments.
    ae::RamDomainStorage checkpoint = user;
    checkpoint.state.insert(local.state.begin(), local.state.end());
    checkpoint.object_scopes.insert(local.object_scopes.begin(), local.object_scopes.end());
    if (!checkpoint_policy || checkpoint_policy->interval) {
      if (replica_state) {
        if (!SerializeUserStorage(checkpoint, *replica_state)) return false;
      } else if (!replica_store.empty() && !SaveUserStorageFile(checkpoint, ReplicaCheckpoint())) {
        return false;
      }
    }
    if (!shared_text) {
      for (auto const& [id, scope] : user.object_scopes) {
        if (auto object = domain->Find(id)) object->SetObjectScope(scope);
      }
    }
    storage = std::move(user);
    local_storage = std::move(local);
    return true;
  }

  bool CommitReplica() {
    ae::RamDomainStorage snapshot;
    SavePersistedObjectGraphToRam(*app, snapshot);
    if (UsesPartitionedReplica()) return CommitPartitionedReplica(std::move(snapshot));
    storage = std::move(snapshot);
    return true;
  }

  bool CommitChatCheckpoint() {
    if (!checkpoint_policy) return CommitReplica();
    if (!checkpoint_policy->interval) return true;
    auto const* room = CurrentRoom();
    return room ? sync->CommitCheckpoint(room->obj_id) : CommitReplica();
  }

  void SetStatus(ChatStatus message) {
    if (status == message) {
      return;
    }
    status = message;
    view_dirty = true;
  }

  void SetError(ChatStatus message) {
    SetStatus(message);
    failed = true;
    RejectPendingCommands();
  }

  void Enqueue(ModelObjectProxy::ModelWork work, std::function<void()> rejected) {
    {
      std::lock_guard lock{command_mutex};
      if (accepting_commands && !stop_requested.load()) {
        commands.push_back({std::move(work), std::move(rejected)});
        return;
      }
    }
    if (rejected) rejected();
  }

  void RejectPendingCommands() {
    std::deque<Command> pending;
    {
      std::lock_guard lock{command_mutex};
      accepting_commands = false;
      pending.swap(commands);
    }
    for (auto& command : pending) {
      if (command.rejected) command.rejected();
    }
  }

  void BindExpected() {
    if (!app->expected.is_valid()) {
      return;
    }
    // Each admission attempt needs a live request ID, including one restored
    // after discovery but before the initial snapshot arrived.
    joining_request = ae::ObjId::GenerateUnique();
    WatchPeer(app->source);
    sync->ExpectInitialState(app->expected, app->source, RoomClass(),
                             [this](SharedNode::ptr value) {
                               if (UsesPartitionedReplica())
                                 value->SetObjectScope({value.id(), {}, false});
                               Observe(*value);
                               app->Attach(std::move(value));
                               SetStatus(ChatStatus::Connected);
                             });
    SetStatus(ChatStatus::WaitingForHost);
  }

  bool InitializeModel() {
    storage = {};
    local_storage = {};
    backing = {};
#if APPTRAVERSE_CHAT_DISTILLATION
    AuthorApplicationEventPrefabs(backing);
#else
    InstallEmbeddedDistilledBacking(backing,
                                    embedded_distilled::chat::kEmbeddedGraph);
    InstallEmbeddedDistilledBacking(backing,
                                    embedded_distilled::chat_local_events::kEmbeddedGraph);
#endif
    bool const partitioned = UsesPartitionedReplica();
    if (partitioned && !OpenReplicaStorage()) return false;
    bool const first_launch = partitioned ? local_storage.state.empty() : storage.state.empty();
    auto& writable = partitioned ? static_cast<ae::IDomainStorage&>(*replica_storage)
                                 : static_cast<ae::IDomainStorage&>(storage);
    model_storage = std::make_unique<OverlayDomainStorage>(
        writable, backing,
        std::set<ae::ObjId>{kApplicationPrefabIds.begin(), kApplicationPrefabIds.end()});
    domain = std::make_unique<ae::Domain>(*model_storage);
#if APPTRAVERSE_CHAT_DISTILLATION
    if (first_launch) {
      app = Application::ptr::Create(
          ae::CreateWith{*domain}.with_id(kApplicationId));
      app->endpoint = native->EndpointId();
      app->name = name;
      if (partitioned) app->SetObjectScope({kReplicaLocalRoot, {}, false});
      InitializeRuntimeNode(*app);
    } else
#endif
    {
      ae::DomainGraph graph{domain.get()};
      auto held = graph.LoadRoot(kApplicationId);
      if (!held || held->GetClassId() != Application::kClassId) {
        return false;
      }
      app = Application::ptr{domain.get(), kApplicationId, {}, held};
    }
    if (partitioned && !shared_text) app->SetObjectScope({kReplicaLocalRoot, {}, false});
    if (!app->BindEventPrefabs()) {
      WriteFatalStderr("invalid ChatSession local event supply\n");
      return false;
    }
#if !APPTRAVERSE_CHAT_DISTILLATION
    if (first_launch) {
      if (!app->endpoint.empty() || !app->name.empty() ||
          app->room.is_valid() || app->expected.is_valid()) {
        return false;
      }
      app->Identify(native->EndpointId(), name);
    }
#endif
    if (app->endpoint != native->EndpointId()) return false;
    // The local session root owns only the current attachment. Fold detached
    // room links out of its history so a later join can import a fresh snapshot.
    if (partitioned) {
      if (shared_text) app->SetObjectScope({kReplicaLocalRoot, {}, false});
      app->SetImmediateEventCompaction(true);
      if (!RestoreReplicaDelivery()) return false;
    }
    Observe(*app);
    link = std::make_unique<ChatLink>(
        *native,
        [this](auto const& source, ae::ObjId room, std::string person_name, ae::ObjId request) {
          OnJoinRequest(source, room, std::move(person_name), request);
        },
        [this](auto const& source, ae::ObjId room) {
          OnResolveRoom(source, room);
        },
        [this](auto const& source, ae::ObjId room, ae::ObjId membership, bool reply) {
          OnLeave(source, room, membership, reply);
        },
        [this](auto const& source, auto const& bytes) {
          if (!shared_text) return true;
          auto* room = CurrentRoom();
          if (room && room->host_uid == source) return true;
          SharedSyncMessage message;
          return DeserializeSharedSyncMessage(bytes, message) &&
                 message.kind != SharedSyncKind::Event;
        });
    sync = std::make_unique<SharedSyncRuntime>(
        *domain, *model_storage, *link,
        // Rebuild retries from the delivery obligations in the native graph.
        native->EndpointId(), [this] { return CommitReplica(); });
    if (checkpoint_policy && !sync->EnableRecoverableDelivery(*checkpoint_policy)) return false;
    if (!shared_text) {
      sync->SetRetiredReplay([this](SharedNode const& node, SharedSyncMessage& event) {
        auto const* room = CurrentRoom();
        if (!room || room->obj_id != node.obj_id) return false;
        auto const key = event.stamp.author_uid + ":" + std::to_string(event.event_id.id());
        auto const item = std::find_if(room->messages.begin(), room->messages.end(),
            [&](auto const& message) { return message.id == key; });
        auto const author = std::find_if(room->participants.begin(), room->participants.end(),
            [&](auto const& person) { return person->link->endpoint_uid == event.stamp.author_uid; });
        if (item == room->messages.end() || author == room->participants.end() ||
            item->author_uid != event.stamp.author_uid) return false;
        if (auto existing = node.domain->Find(event.event_id)) {
          if (existing->GetClassId() != TextEvent::kClassId) return false;
          return CaptureSharedGraph(*existing, event.graph);
        }
        auto restored = app->NewRoomEvent(&ApplicationEventPrefabs::message, event.event_id);
        if (!restored.is_valid()) return false;
        restored->author = *author;
        restored->text = item->text;
        return CaptureSharedGraph(*restored, event.graph);
      });
      sync->SetRelayPolicy([this](SharedNode const& node, SharedSyncMessage const& message,
                                  std::optional<std::string_view> endpoint) {
        auto const* room = CurrentRoom();
        auto const root = message.graph.layers.find(message.graph.root_id);
        if (!room || room->obj_id != node.obj_id ||
            root == message.graph.layers.end() || !root->second ||
            !root->second->contains(TextEvent::kClassId)) {
          return false;
        }
        return RoomRelays(*room, endpoint);
      });
    }
    if (!app->BindRoomOrigins(*sync, backing)) {
      WriteFatalStderr("invalid SharedNode room event origins\n");
      return false;
    }
    if (app->room.is_valid()) {
      if (!ValidateRoomCheckpoint(*app->room)) return false;
      sync->RegisterNode(app->room);
      Observe(*app->room);
      auto const* room = CurrentRoom();
      if (room && !managed_room_replica.empty() &&
          HostedReplica(*room) != managed_room_replica) return false;
      if (!shared_text && room && RoomRelays(*room, native->EndpointId()) &&
          !sync->RecoverRetainedRelays(room->obj_id, [](Event const& event, std::string_view author) {
            // Normal chat never modifies a text event or its participant/link
            // after admission. Membership events need their original frame.
            if (event.GetClassId() != TextEvent::kClassId) return false;
            auto const& text = static_cast<TextEvent const&>(event);
            return text.author.is_valid() && text.author->link.is_valid() &&
                   text.author->link->endpoint_uid == author;
          })) {
        return false;
      }
    }
    if (!CommitReplica()) {
      return false;
    }
    SetStatus(app->room.is_valid() ? ChatStatus::Restored
                                   : ChatStatus::EnterHost);
    BindExpected();
    return true;
  }

  void CreateRoom() {
    if (failed || !sync || CurrentRoom() || app->expected.is_valid()) {
      return;
    }
    auto host = MakeParticipant(*domain, native->EndpointId(), app->name);
    Room::ptr room;
    if (shared_text) {
      room = TextRoom::ptr::Create(ae::CreateWith{*domain});
    } else if (!managed_room_replica.empty()) {
      auto hosted = HostedRoom::ptr::Create(ae::CreateWith{*domain});
      hosted->replica_uid = managed_room_replica;
      room = std::move(hosted);
    } else {
      room = Room::ptr::Create(ae::CreateWith{*domain});
    }
    if (UsesPartitionedReplica()) room->SetObjectScope({room.id(), {}, false});
    room->host_uid = native->EndpointId();
    room->participants = {host};
    room->links = {host->link};
    if (!shared_text && !managed_room_replica.empty()) {
      auto replica = MakeParticipant(*domain, managed_room_replica, "Silent replica");
      room->participants.push_back(replica);
      room->links.push_back(replica->link);
    }
    SharedSyncRuntime::InitializeLocalState(*room);
    InitializeRuntimeNode(*room);
    Observe(*room);
    app->Attach(room);
    sync->RegisterNode(room);
    if (!CommitReplica()) {
      SetError(ChatStatus::RoomCommitFailed);
      return;
    }
    SetStatus(ChatStatus::RoomCreated);
  }

  void JoinRoom(std::string invite) {
    if (failed || !sync || CurrentRoom() || app->expected.is_valid()) {
      return;
    }
    auto host = Trim(std::move(invite));
    std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) {
      return c >= 'A' && c <= 'F' ? static_cast<char>(c + ('a' - 'A'))
                                : static_cast<char>(c);
    });
    if (host.size() != 36 || host == native->EndpointId() ||
        !WatchPeer(host)) {
      SetStatus(ChatStatus::InvalidHostId);
      return;
    }
    resolving_host = std::move(host);
    next_join_request = 0;
    SetStatus(ChatStatus::FindingRoom);
  }

  void OnResolveRoom(std::string const& source, ae::ObjId room_id) {
    if (failed || !sync) return;
    if (!room_id.is_valid()) {
      auto* room = CurrentRoom();
      if (room && room->host_uid == native->EndpointId()) {
        room_replies.insert_or_assign(source, room->obj_id);
      }
      return;
    }
    // Only the selected host can supply the room to expect. Do not accept
    // unsolicited snapshots or discovery replies from other participants.
    if (source != resolving_host || CurrentRoom() || app->expected.is_valid())
      return;
    app->Expect(room_id, source);
    resolving_host.clear();
    if (!CommitReplica()) {
      SetError(ChatStatus::HostCommitFailed);
      return;
    }
    BindExpected();
    next_join_request = 0;
  }

  bool AppendText(std::string line) {
    auto* room = CurrentRoom();
    if (!shared_text || failed || !sync || !room ||
        room->host_uid != native->EndpointId() || line.size() > 8192) {
      return false;
    }
    auto event = app->NewRoomEvent(&ApplicationEventPrefabs::append);
    event->line = std::move(line);
    return sync->CommitLocal(room->obj_id, std::move(event));
  }

  bool RemoveParticipant(std::string const& uid) {
    auto* room = CurrentRoom();
    if (!shared_text || failed || !sync || !room ||
        room->host_uid != native->EndpointId()) {
      return false;
    }
    auto event = app->NewRoomEvent(&ApplicationEventPrefabs::remove);
    event->uid = uid;
    return sync->CommitLocal(room->obj_id, std::move(event));
  }

  void LeaveRoom(std::function<void(bool)> completed) {
    auto* room = CurrentRoom();
    if (!shared_text || failed || !sync || !room || leaving ||
        room->host_uid == native->EndpointId()) {
      completed(false);
      return;
    }
    auto const member = std::find_if(room->links.begin(), room->links.end(),
                                     [&](auto const& link) {
      return link->endpoint_uid == native->EndpointId();
    });
    if (member == room->links.end()) {
      completed(false);
      return;
    }
    leaving_membership = member->id();
    leaving = std::move(completed);
    next_leave_request = 0;
  }

  void OnLeave(std::string const& source, ae::ObjId room_id,
               ae::ObjId membership, bool reply) {
    auto* room = CurrentRoom();
    if (!shared_text || failed || !sync || !room || room->obj_id != room_id) return;
    if (reply) {
      if (!leaving || room->host_uid != source ||
          leaving_membership != membership) return;
      auto completed = std::exchange(leaving, {});
      sync->UnregisterNode(room_id);
      app->Attach({});
      completed(CommitReplica());
      return;
    }
    if (room->host_uid != native->EndpointId() || source == room->host_uid) return;
    auto const member = std::any_of(room->links.begin(), room->links.end(),
                                    [&](auto const& link) {
      return link.id() == membership && link->endpoint_uid == source;
    });
    if (!member || RemoveParticipant(source)) {
      leave_replies.insert_or_assign(source, std::pair{room_id, membership});
    }
  }

  bool Send(std::string text) {
    if (shared_text) return false;
    text = Trim(std::move(text));
    auto* room = CurrentRoom();
    if (failed || !sync || !room || text.empty()) {
      return false;
    }
    if (text.size() > 8192) {
      SetStatus(ChatStatus::MessageTooLong);
      return false;
    }
    auto const author = std::find_if(
        room->participants.begin(), room->participants.end(),
        [this](auto const& person) {
          return person->link->endpoint_uid == native->EndpointId();
        });
    if (author == room->participants.end()) {
      SetError(ChatStatus::NotMember);
      return false;
    }
    auto event = app->NewRoomEvent(&ApplicationEventPrefabs::message);
    event->author = *author;
    event->text = std::move(text);
    auto const message_id = native->EndpointId() + ":" +
        std::to_string(event->obj_id.id());
    if (!sync->CommitLocal(room->obj_id, std::move(event))) {
      SetError(ChatStatus::MessageCommitFailed);
      return false;
    }
    local_message_start_us.emplace(message_id, current_monotonic_us);
    SetStatus(ChatStatus::Connected);
    // Publish the committed row before servicing any peer writes or retries.
    Publish();
    return true;
  }

  void OnJoinRequest(std::string const& source, ae::ObjId room_id,
                     std::string person_name, ae::ObjId request) {
    auto* room = CurrentRoom();
    person_name = Trim(std::move(person_name));
    if (failed || !room || !sync || room->obj_id != room_id ||
        room->host_uid != native->EndpointId() || person_name.empty()) {
      return;
    }
    // A request identity belongs to one fresh RAM replica. Retries never
    // replace its frozen packet, including delayed duplicates after the ACK.
    if(seen_join_requests[source].contains(request))return;
    auto const known = std::any_of(
        room->links.begin(), room->links.end(),
        [&](auto const& peer) { return peer->endpoint_uid == source; });
    if (known) {
      if(!sync->QueueInitialState(room_id,source,true)){
        SetError(ChatStatus::SnapshotFailed);
        return;
      }
      seen_join_requests[source].insert(request);
      return;
    }
    if (!WatchPeer(source)) {
      return;
    }
    auto event = app->NewRoomEvent(&ApplicationEventPrefabs::join);
    event->person = MakeParticipant(*domain, source, std::move(person_name));
    if (!sync->AdmitPeer(room_id, std::move(event), source)) {
      SetError(ChatStatus::AdmissionFailed);
    } else seen_join_requests[source].insert(request);
  }

  void DrainCommands() {
    std::deque<Command> pending;
    {
      std::lock_guard lock{command_mutex};
      pending.swap(commands);
    }
    for (auto& command : pending) {
      command.work(*domain);
    }
  }

  void ObservePeerPaths() {
    PeerPaths paths;
    if (auto* room = CurrentRoom(); room && room->links.size() > 1) {
      paths.tcp = paths.udp = true;
      for (auto const& peer : room->links) {
        if (peer->endpoint_uid == native->EndpointId()) continue;
        auto const path = native->PeerPath(peer->endpoint_uid);
        paths.routes.emplace_back(peer->endpoint_uid, path.route);
        paths.tcp &= path.tcp && !path.udp;
        paths.udp &= path.udp && !path.tcp;
      }
    }
    // A path can change while the peer remains online throughout.
    if (paths != last_peer_paths) {
      last_peer_paths = paths;
      view_dirty = true;
    }
  }

  void Publish() {
    view_dirty = false;
    ChatView next;
    next.push_registered=!push_token.empty()&&registered_token==push_token;
    next.push_notify_status=push_notify_status;
    next.push_notify_request=push_notify_request;
    next.status_code = status;
    next.status = ChatStatusText(status);
    next.ready = sync && !failed && !finished && !sync->failed();
    next.failed = failed || (sync && sync->failed());
    if(connection)next.connection=connection->Observation();
    if(finished)next.connection.phase=TransportPhase::Stopped;
    next.locally_online=next.connection.phase==TransportPhase::Connected;
    if (native) {
      next.local_uid = native->EndpointId();
    }
    if (auto* room = CurrentRoom()) {
      next.in_room = true;
      if (shared_text) next.document_text = static_cast<TextRoom*>(room)->text;
      next.retained_events = room->journal.size();
      for (auto const& peer : room->local_state->peers) {
        next.pending_packets += peer->pending_packets.size();
        next.pending_progress_packets += std::count_if(
            peer->pending_packets.begin(), peer->pending_packets.end(),
            [](auto const& packet) { return packet.progress; });
      }
      next.tcp_path_verified = last_peer_paths.tcp;
      next.udp_path_verified = last_peer_paths.udp;
      next.invite = room->host_uid;
      for (auto const& person : room->participants) {
        auto const& uid = person->link->endpoint_uid;
        auto observation=std::find_if(next.connection.presence.begin(),next.connection.presence.end(),[&](auto const& p){return p.target==PresenceTarget{PresenceScope::Endpoint,uid};});
        auto remote=observation==next.connection.presence.end()?PresenceState::Unknown:observation->state;
        auto const availability =
            uid == next.local_uid
                ? (next.locally_online ? LinkAvailability::Online
                                       : LinkAvailability::Offline)
                : (remote==PresenceState::Online?LinkAvailability::Online:remote==PresenceState::Offline?LinkAvailability::Offline:LinkAvailability::Unknown);
        auto const presence =
            availability == LinkAvailability::Online    ? Presence::Online
            : availability == LinkAvailability::Offline ? Presence::Offline
                                                        : Presence::Unknown;
        auto const path = std::find_if(last_peer_paths.routes.begin(),
                                       last_peer_paths.routes.end(),
                                       [&](auto const& entry) { return entry.first == uid; });
        auto const route = path == last_peer_paths.routes.end()
                               ? ConnectionRoute::Unknown : path->second;
        auto const state = std::find_if(room->local_state->peers.begin(),
                                        room->local_state->peers.end(),
                                        [&](auto const& peer) {
          return peer->link.id() == person->link.id();
        });
        bool const confirmed = uid == next.local_uid ||
            (state != room->local_state->peers.end() && (*state)->initial_complete);
        next.participants.push_back({person->name, uid, presence, route, confirmed});
      }
      auto const published_at_utc_us = shared_text && text_view_attached
          ? std::optional<std::int64_t>{std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count()}
          : std::nullopt;
      for (auto const& message : room->messages) {
        bool delivered = false;
        auto separator = message.id.rfind(':');
        std::uint32_t raw_id = 0;
        if (separator != std::string::npos) {
          auto digits = message.id.substr(separator + 1);
          auto parsed = std::from_chars(digits.data(), digits.data()+digits.size(), raw_id);
          if (parsed.ec == std::errc{} && parsed.ptr == digits.data()+digits.size()) {
            bool has_recipient = false;
            delivered = true;
            for (auto const& peer : room->local_state->peers) {
              if (peer->link->endpoint_uid == message.author_uid) continue;
              has_recipient = true;
              delivered = delivered && peer->HasDelivered(ae::ObjId{raw_id});
            }
            delivered = delivered && has_recipient;
          }
        }
        if (delivered && message.author_uid == next.local_uid) {
          auto started = local_message_start_us.find(message.id);
          if (started != local_message_start_us.end() &&
              current_monotonic_us >= started->second) {
            local_message_ack_elapsed_us.emplace(
                message.id, current_monotonic_us - started->second);
            local_message_start_us.erase(started);
          }
        }
        next.messages.push_back(message.author_name + ": " + message.text);
        next.message_records.push_back({message.id, message.author_uid,
                                        message.author_name, message.text,
                                        room->message_times.contains(message.id)?room->message_times.at(message.id):0,delivered,
                                        local_message_ack_elapsed_us.contains(message.id)
                                            ? std::optional<std::uint64_t>{local_message_ack_elapsed_us.at(message.id)}
                                            : std::nullopt});
        if (shared_text && message.author_uid != next.local_uid) {
          next.message_records.back().received_at_utc_us =
              text_received.try_emplace(message.id, published_at_utc_us).first->second;
        }
      }
    } else if (app.is_valid() && app->expected.is_valid()) {
      next.invite = app->source;
    } else if (!resolving_host.empty()) {
      next.invite = resolving_host;
    }
    if (shared_text) {
      text_view_attached = next.in_room;
      if (!next.in_room) text_received.clear();
    }
    next.connection.graph_attached=next.in_room;
    next.connection.pending_data=next.pending_packets-next.pending_progress_packets;
    next.connection.pending_progress=next.pending_progress_packets;
    {
      std::lock_guard lock{view_mutex};
      if (view == next) {
        return;
      }
      view = std::move(next);
    }
    if (on_changed) {
      on_changed();
    }
  }

  void Run() {
    struct CompleteCommands {
      Impl& owner;
      ~CompleteCommands() { owner.RejectPendingCommands(); }
    } complete_commands{*this};
    failed = false;
    finished = false;
    last_peer_paths = {};
    view_dirty = true;
    room_replies.clear();
    leave_replies.clear();
    text_view_attached = false;
    text_received.clear();
    resume_node = {};
    resumed_peers.clear();
    if (!replica_state) {
      if (checkpoint_policy && replica_store.empty()) replica_store = profile / "replica";
      // Reject unsupported replica formats before opening the SDK profile.
      if (HasUnsupportedReplica() || (prepare_profile && !prepare_profile())) {
        SetError(ChatStatus::OpenProfileFailed);
        finished = true;
        Publish();
        return;
      }
    }
    if (name.size() > 256) {
      SetError(ChatStatus::NameTooLong);
      Publish();
      return;
    }
    EnsureSharedNodeRegistration();
    std::filesystem::path sdk_profile;
    if (!replica_state) {
      std::error_code directory_error;
      std::filesystem::create_directories(profile, directory_error);
      if (directory_error) {
        SetError(ChatStatus::CreateProfileFailed);
        Publish();
        return;
      }
      sdk_profile = profile / "sdk";
    }
    auto adapters = adapters_factory ? adapters_factory(sdk_profile)
                                     : ConnectionAdapters{};
    if (!adapters.transport || !adapters.presence) {
      SetError(ChatStatus::ConnectionFailed);
      Publish();
      return;
    }
    connection = std::make_unique<ConnectionRuntime>(std::move(adapters));
    native=&connection->Transport();
    SetStatus(ChatStatus::Connecting);
    while (!stop_requested.load()) {
      auto time=ReadConnectionTime();
      auto const now=time.monotonic_us;
      current_monotonic_us = now;
      NetworkObservation network;
      {std::lock_guard lock{network_mutex};network=pending_network;}
      connection->NetworkChanged(network);
      connection->Service(time);
      if (native->Phase() == TransportPhase::Failed && !failed)
        SetError(ChatStatus::ConnectionFailed);
      if(!sync&&!failed&&native->Ready()){
        if (!push_service.empty()) {
          native->ConfigureRawService(push_service,
              [this](auto const&, auto const& bytes) {
                bool const valid = push_reader.Feed(bytes, [this](push::Packet const& p) {
                  if (p.method == (push_registration_method | 0x80) && p.request == registration_request && p.status == 0)
                    registered_token = push_token;
                  if (p.method == 0x82 && p.request > push_notify_request && p.request < push_request) {
                    push_notify_status = p.status;
                    push_notify_request = p.request;
                  }
                  view_dirty = true;
                });
                if (!valid) std::cerr << "Rejected malformed push response\n";
              }, [this] { push_reader.Reset(); });
        }
        // Flush only the independently owned SDK identity, before any chat model.
        if (!replica_state && flush_profile && !flush_profile())
          SetError(ChatStatus::IdentitySaveFailed);
        if (!failed && !InitializeModel()) {
          SetError(ChatStatus::InitializationFailed);
          if (UsesPartitionedReplica()) {
            sync.reset();
            link.reset();
            app = {};
            break;
          }
        }
      }
      auto observed=connection->Observation();
      if(observed!=last_connection){last_connection=std::move(observed);view_dirty=true;}
      if (sync && !failed) {
        // The SDK can free a peer's write slot after its receive callback.
        // Give discovery a turn before ordinary retransmissions refill it.
        std::erase_if(room_replies, [this](auto const& reply) {
          return link->ResolveRoom(reply.first, reply.second);
        });
        DrainCommands();
        std::erase_if(leave_replies, [this](auto const& reply) {
          return link->LeaveRoom(reply.first, reply.second.first,
                                 reply.second.second, true);
        });
        if (auto* room = CurrentRoom()) {
          if (leaving && now >= next_leave_request) {
            link->LeaveRoom(room->host_uid, room->obj_id, leaving_membership, false);
            next_leave_request = now + 1000000ULL;
          }
          for (auto const& peer : room->links) {
            if (peer->endpoint_uid != native->EndpointId()) {
              WatchPeer(peer->endpoint_uid);
            }
          }
          ResumePeers(*room);
        }

        ServicePush(now);
        if(auto* room=CurrentRoom()) {
          Observe(*room->local_state);
          for(auto const& peer:room->local_state->peers) Observe(*peer);
        }
        if (!resolving_host.empty() && now >= next_join_request) {
          link->ResolveRoom(resolving_host);
          next_join_request = now + 1000000ULL;
        } else if (app->expected.is_valid() && now >= next_join_request) {
          link->RequestJoin(app->source, app->expected, app->name, joining_request);
          next_join_request = now + 1000000ULL;
        }
        sync->Service(now);
        if (auto* room = CurrentRoom(); room && !checkpoint_policy && now >= next_progress) {
          if (!sync->PublishProgress(room->obj_id)) {
            SetError(ChatStatus::DeliveryCommitFailed);
          } else {
            // Refusal is normal until every member has confirmed the prefix.
            (void)sync->CompactConfirmed(room->obj_id);
          }
          next_progress = now + 1000000ULL;
        }
        if (sync->failed()) {
          SetError(ChatStatus::StateCommitFailed);
        }
      }
      ObservePeerPaths();
      if (view_dirty) {
        Publish();
      }
      std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    // Complete commands already accepted by the proxy before shutdown.
    if (!failed && sync) {
      DrainCommands();
      // A host-managed session exchanges its final checkpoint through IPC.
      if (!replica_state && checkpoint_policy && checkpoint_policy->interval &&
          !CommitChatCheckpoint())
        SetError(ChatStatus::CheckpointFailed);
    }
    if (leaving) std::exchange(leaving, {})(false);
    finished = true;
    if (!failed) {
      SetStatus(ChatStatus::Stopped);
    }
    Publish();
    // Cancel callbacks and transport before their domain and SDK dependencies.
    sync.reset();
    link.reset();
    native=nullptr;
    connection.reset();
    app = {};
    domain.reset();
    model_storage.reset();
    replica_storage.reset();

  }
};

#if APPTRAVERSE_CHAT_DISTILLATION
bool ExportChatInitialSupply(std::filesystem::path const& output) {
  EnsureSharedNodeRegistration();
  ae::RamDomainStorage supply;
  ae::Domain domain{supply};
  auto root =
      Application::ptr::Create(ae::CreateWith{domain}.with_id(kApplicationId));
  root->endpoint = {};
  root->name = {};
  root->room = {};
  root->expected = {};
  root->source = {};
  InitializeRuntimeNode(*root);
  FinalizeDistilledGraph(*root);
  StabilizeDistilledPersistentSnapshot(*root);
  SaveDistilledRoot(*root);
  return WriteEmbeddedDistilledSupplyHeader(
      output, "chat", "APPTRAVERSE_EMBEDDED_CHAT_SUPPLY_H_", kApplicationId, {},
      supply, CollectStoredObjectIds(supply));
}

bool ExportChatLocalEventSupply(std::filesystem::path const& output) {
  EnsureSharedNodeRegistration();
  ae::RamDomainStorage backing;
  AuthorApplicationEventPrefabs(backing);
  return WriteEmbeddedDistilledSupplyHeader(
      output, "chat_local_events", "APPTRAVERSE_EMBEDDED_CHAT_LOCAL_EVENTS_H_",
      kApplicationEventPrefabsId,
      {kApplicationPrefabIds.begin(), kApplicationPrefabIds.end()}, backing,
      CollectStoredObjectIds(backing));
}
#endif

ChatSession::ChatSession(std::filesystem::path profile, std::string name,
                         Changed changed, PrepareProfile prepare_profile,
                         FlushProfile flush_profile, AdaptersFactory adapters)
    : impl_{std::make_unique<Impl>(std::move(profile), std::move(name),
                                   std::move(changed),
                                   std::move(prepare_profile),
                                   std::move(flush_profile),
                                   std::move(adapters))} {}
ChatSession::~ChatSession() { Stop(); }
void ChatSession::SetReplicaStore(std::filesystem::path directory) {
  impl_->replica_state.reset();
  impl_->replica_store = std::move(directory);
}

void ChatSession::SetReplicaState(std::vector<std::uint8_t> snapshot) {
  impl_->replica_store.clear();
  impl_->replica_state = std::move(snapshot);
}
bool ChatSession::SetCheckpointInterval(std::optional<std::chrono::microseconds> interval) {
  if (interval && interval->count() < 0) return false;
  impl_->checkpoint_policy = SharedSyncCheckpointPolicy{interval, true};
  return true;
}
bool ChatSession::ConfigureCheckpointsFromEnvironment() {
  auto const* setting = std::getenv("APPTRAVERSE_SHARED_NODE_CHECKPOINT_INTERVAL_MS");
  if (!setting) return SetCheckpointInterval(kChatCheckpointInterval);
  std::string_view const text{setting};
  if (text == "disabled") return SetCheckpointInterval(std::nullopt);
  if (text.empty() || (text.size() > 1 && text.front() == '0') ||
      text.front() < '0' || text.front() > '9') return false;
  using Rep = std::chrono::microseconds::rep;
  Rep millis{};
  auto const last = text.data() + text.size();
  auto const [end, error] = std::from_chars(text.data(), last, millis);
  if (error != std::errc{} || end != last || millis > std::numeric_limits<Rep>::max() / 1000)
    return false;
  return SetCheckpointInterval(std::chrono::milliseconds{millis});
}
bool ChatSession::CheckpointWritesEnabled() const {
  return impl_->checkpoint_policy ? impl_->checkpoint_policy->interval.has_value()
                                 : impl_->replica_state.has_value() || !impl_->replica_store.empty();
}
void ChatSession::ConfigurePush(std::string uid) {
  std::transform(uid.begin(),uid.end(),uid.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
  impl_->push_service=std::move(uid);
}
void ChatSession::RegisterPushToken(std::string token, bool apple) {
  if(token.empty()||token.size()>push::kMaxValue||!push::ValidUtf8(token)){
    std::cerr<<"Rejected invalid push token\n";
    return;
  }
  impl_->proxy.EnqueueModelWork([impl=impl_.get(),token=std::move(token),apple](ae::Domain&){
    // onResume fetches the current token again. Preserve an existing ACK or
    // in-flight request when it has not actually changed.
    auto const method=static_cast<std::uint8_t>(apple?3:1);
    if(impl->push_token==token&&impl->push_registration_method==method)return;
    impl->push_registration_method=method;
    impl->push_token=token;impl->registered_token.clear();impl->registration_request=0;impl->next_registration=0;
    impl->view_dirty=true;
  });
}
void ChatSession::RegisterWebPush(std::string endpoint) {
  if(endpoint.empty()||endpoint.size()>push::kMaxValue||!push::ValidUtf8(endpoint))return;
  impl_->proxy.EnqueueModelWork([impl=impl_.get(),endpoint=std::move(endpoint)](ae::Domain&){
    if(impl->push_token==endpoint&&impl->push_registration_method==4)return;
    impl->push_registration_method=4;
    impl->push_token=endpoint;impl->registered_token.clear();impl->registration_request=0;impl->next_registration=0;
    impl->view_dirty=true;
  });
}
void ChatSession::NotifyPushPeers() {
  impl_->proxy.EnqueueModelWork([impl=impl_.get()](ae::Domain&){impl->NotifyPush();});
}
void ChatSession::Start() {
  std::lock_guard lock{impl_->lifecycle_mutex};
  if (impl_->thread.joinable()) {
    return;
  }
  impl_->stop_requested.store(false);
  {
    std::lock_guard commands_lock{impl_->command_mutex};
    impl_->accepting_commands = true;
  }
  impl_->thread = std::thread{[impl = impl_.get()] { impl->Run(); }};
}
void ChatSession::Stop() {
  std::lock_guard lock{impl_->lifecycle_mutex};
  impl_->stop_requested.store(true);
  if (impl_->thread.joinable()) {
    impl_->thread.join();
  }
  impl_->RejectPendingCommands();
}
void ChatSession::NetworkChanged(NetworkObservation value) {
  std::lock_guard lock{impl_->network_mutex};impl_->pending_network=value;
}
void ChatSession::Checkpoint(std::function<void(bool)> completion, CheckpointMode mode) {
  auto reject = [completion] { completion(false); };
  impl_->Enqueue(
      [impl = impl_.get(), completion = std::move(completion), mode](ae::Domain&) {
        if (impl->failed || !impl->sync || impl->sync->failed()) {
          completion(false);
          return;
        }
        bool const ok = mode == CheckpointMode::InspectSaved || impl->CommitChatCheckpoint();
        if (!ok) impl->SetError(ChatStatus::CheckpointFailed);
        completion(ok);
      }, std::move(reject));
}

void ChatSession::CheckpointState(
    std::function<void(std::optional<std::vector<std::uint8_t>>)> completion, CheckpointMode mode) {
  if (!impl_->replica_state) {
    completion(std::nullopt);
    return;
  }
  Checkpoint([impl = impl_.get(), completion = std::move(completion)](bool ok) {
    completion(ok ? impl->replica_state : std::nullopt);
  }, mode);
}
void ChatSession::EnableSharedText() { impl_->shared_text = true; }
void ChatSession::EnableManagedRoomRelay() { impl_->managed_room_relay = true; }
void ChatSession::SetManagedRoomReplica(std::string uid) {
  impl_->managed_room_replica = std::move(uid);
}
void ChatSession::AppendText(std::string line, std::function<void(bool)> committed) {
  auto reject = [committed] { committed(false); };
  impl_->Enqueue([impl = impl_.get(), line = std::move(line),
                  committed = std::move(committed)](ae::Domain&) {
    committed(impl->AppendText(line));
  }, std::move(reject));
}
void ChatSession::RemoveParticipant(std::string uid, std::function<void(bool)> committed) {
  auto reject = [committed] { committed(false); };
  impl_->Enqueue([impl = impl_.get(), uid = std::move(uid),
                  committed = std::move(committed)](ae::Domain&) {
    committed(impl->RemoveParticipant(uid));
  }, std::move(reject));
}
void ChatSession::LeaveRoom(std::function<void(bool)> completed) {
  auto reject = [completed] { completed(false); };
  impl_->Enqueue([impl = impl_.get(), completed = std::move(completed)](ae::Domain&) mutable {
    impl->LeaveRoom(std::move(completed));
  }, std::move(reject));
}
void ChatSession::CreateRoom() {
  impl_->proxy.EnqueueModelWork(
      [impl = impl_.get()](ae::Domain&) { impl->CreateRoom(); });
}
void ChatSession::JoinRoom(std::string invite) {
  impl_->proxy.EnqueueModelWork(
      [impl = impl_.get(), invite = std::move(invite)](ae::Domain&) {
        impl->JoinRoom(invite);
      });
}
void ChatSession::Send(std::string text) {
  impl_->proxy.EnqueueModelWork([impl = impl_.get(), text = std::move(text)](
                                    ae::Domain&) { impl->Send(text); });
}
void ChatSession::Send(std::string text, std::function<void(bool)> committed) {
  auto const queued_at=MonotonicMicros();
  auto reject = [committed] { committed(false); };
  impl_->Enqueue(
      [impl = impl_.get(), text = std::move(text),
       committed = std::move(committed), queued_at](ae::Domain&) {
        auto const started=MonotonicMicros();
        bool const accepted=impl->Send(text);
        auto const completed=MonotonicMicros();
        // No message content or credentials. Distinguish a delayed local commit
        // from transport queueing; Online/FCM ACKs do not settle this operation.
        std::clog<<"Chat send accepted="<<accepted
                 <<" queue_ms="<<(started-queued_at)/1000
                 <<" commit_ms="<<(completed-started)/1000<<'\n';
        committed(accepted);
      }, std::move(reject));
}
ChatView ChatSession::View() const {
  std::lock_guard lock{impl_->view_mutex};
  return impl_->view;
}

}  // namespace apptraverse::chat
