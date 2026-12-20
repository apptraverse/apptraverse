#include "editor_mailbox.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>
#include <utility>

#include "aether-miscpp/serialization/binary_archive.h"
#include "aether-objects/domain_storage/ram_domain_storage.h"
#include "apptraverse/event_for.h"
#include "apptraverse/node_for.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_sync.h"
#include "apptraverse/single_file_user_storage.h"
#include "../update_lab/wire.h"

#ifndef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
#include "generated/editor_mailbox_event_supply.h"
#endif

namespace apptraverse::example::shared_editor {
namespace {
constexpr ae::ObjId kMailboxRootId{0x7e000002};
// The private supply IDs stay below the generated ID range of the service store.
constexpr ae::ObjId kMailboxEventPrefabs{1};
constexpr ae::ObjId kRegisterScopePrefab{2};
constexpr ae::ObjId kStorePacketPrefab{3};
constexpr ae::ObjId kDeliverPacketPrefab{4};
constexpr std::uint64_t kRetry = 1000000;
enum class Operation : std::uint8_t {
  Register = 1, Put, Poll, Relay, Receipt, Stored, Delivered, Rejected
};
struct Key {
  ae::ObjId document, packet;
  std::string sender, recipient;
  std::uint8_t kind{};
  AE_REFLECT_MEMBERS(document, packet, sender, recipient, kind)
  auto Tuple() const { return std::tie(document, packet, sender, recipient, kind); }
  bool operator==(Key const&) const = default;
  bool operator<(Key const& other) const { return Tuple() < other.Tuple(); }
};
struct Envelope {
  std::uint32_t protocol{0x454d4231};
  Operation operation{Operation::Put};
  std::string app_id{kEditorMailboxAppId}, host;
  Key key;
  std::vector<std::string> members;
  std::vector<std::uint8_t> payload;
  AE_REFLECT_MEMBERS(protocol, operation, app_id, host, key, members, payload)
};
bool Encode(Envelope const& value, std::vector<std::uint8_t>& bytes) {
  ae::seri::BinaryVectorBuffer buffer{bytes};
  ae::seri::BinaryArchive archive{buffer};
  return archive.Save(value).IsOk();
}
bool Decode(std::vector<std::uint8_t> const& bytes, Envelope& value) {
  auto copy = bytes;
  ae::seri::BinaryVectorBuffer buffer{copy};
  ae::seri::BinaryArchive archive{buffer};
  return archive.Load(value).IsOk() &&
      archive.buffer().read_position() == copy.size() &&
      value.protocol == 0x454d4231 && value.operation >= Operation::Register &&
      value.operation <= Operation::Rejected && !value.app_id.empty();
}
bool SendEnvelope(IByteLink& transport, std::string const& destination, Envelope const& value) {
  std::vector<std::uint8_t> bytes;
  return Encode(value, bytes) && transport.Send(destination, bytes);
}
struct Scope {
  std::string app_id, host;
  ae::ObjId document;
  std::vector<std::string> members;
  AE_REFLECT_MEMBERS(app_id, host, document, members)
  bool operator==(Scope const&) const = default;
};
struct Record {
  std::string app_id;
  Key key;
  std::vector<std::uint8_t> payload;
  bool delivered{};
  AE_REFLECT_MEMBERS(app_id, key, payload, delivered)
};

class RegisterScopeEvent;
class StorePacketEvent;
class DeliverPacketEvent;
class MailboxRoot : public NodeFor<MailboxRoot> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::MailboxRoot",
                           MailboxRoot, Node, 0)
 protected:
  MailboxRoot() = default;
 public:
  explicit MailboxRoot(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(scopes), AE_MMBR(records))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) { d(base_, scopes, records); }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const { d(base_, scopes, records); }
  void Apply(RegisterScopeEvent const&);
  void Apply(StorePacketEvent const&);
  void Apply(DeliverPacketEvent const&);
  std::vector<Scope> scopes;
  std::vector<Record> records;
};
class RegisterScopeEvent : public EventFor<MailboxRoot, RegisterScopeEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::RegisterMailboxScope",
                           RegisterScopeEvent, Event, 0)
 protected:
  RegisterScopeEvent() = default;
 public:
  explicit RegisterScopeEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(scope))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) { d(base_, scope); }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const { d(base_, scope); }
  Scope scope;
};
class StorePacketEvent : public EventFor<MailboxRoot, StorePacketEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::StoreMailboxPacket",
                           StorePacketEvent, Event, 0)
 protected:
  StorePacketEvent() = default;
 public:
  explicit StorePacketEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(record))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) { d(base_, record); }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const { d(base_, record); }
  Record record;
};
class DeliverPacketEvent : public EventFor<MailboxRoot, DeliverPacketEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::DeliverMailboxPacket",
                           DeliverPacketEvent, Event, 0)
 protected:
  DeliverPacketEvent() = default;
 public:
  explicit DeliverPacketEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(app_id), AE_MMBR(key))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) { d(base_, app_id, key); }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const { d(base_, app_id, key); }
  std::string app_id;
  Key key;
};

class MailboxEventPrefabs final : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::MailboxEventPrefabs",
                           MailboxEventPrefabs, ae::Obj, 0)
 protected:
  MailboxEventPrefabs() = default;

 public:
  explicit MailboxEventPrefabs(ae::ObjProp prop) : Obj{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(register_scope), AE_MMBR(store_packet), AE_MMBR(deliver_packet))
  template <typename Archive>
  void Load(ae::Version<0>, Archive& archive) {
    archive(base_, register_scope, store_packet, deliver_packet);
  }
  template <typename Archive>
  void Save(ae::Version<0>, Archive& archive) const {
    archive(base_, register_scope, store_packet, deliver_packet);
  }

  RegisterScopeEvent::ptr register_scope;
  StorePacketEvent::ptr store_packet;
  DeliverPacketEvent::ptr deliver_packet;
};

void MailboxRoot::Apply(RegisterScopeEvent const& event) {
  auto found = std::find_if(scopes.begin(), scopes.end(), [&](auto const& scope) {
    return scope.app_id == event.scope.app_id && scope.document == event.scope.document;
  });
  if (found == scopes.end()) scopes.push_back(event.scope);
  else *found = event.scope;
  NoteMaterializedChange();
}
void MailboxRoot::Apply(StorePacketEvent const& event) {
  records.push_back(event.record);
  NoteMaterializedChange();
}
void MailboxRoot::Apply(DeliverPacketEvent const& event) {
  for (auto& record : records)
    if (record.app_id == event.app_id && record.key == event.key) record.delivered = true;
  NoteMaterializedChange();
}
APPTRAVERSE_REGISTER(MailboxRoot);
APPTRAVERSE_REGISTER(RegisterScopeEvent);
APPTRAVERSE_REGISTER(StorePacketEvent);
APPTRAVERSE_REGISTER(DeliverPacketEvent);
APPTRAVERSE_REGISTER(MailboxEventPrefabs);

#ifdef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
template <typename EventType>
ae::ObjPtr<EventType> AuthorMailboxPrefab(ae::Domain& author, ae::ObjId id,
                                         ae::ObjectScope const& scope) {
  auto event = ae::ObjPtr<EventType>::Create(ae::CreateWith{author}.with_id(id));
  event->SetObjectScope(scope);
  event.SetFlags(event.flags() | ae::ObjFlags::kUnloadedByDefault);
  return event;
}
#endif
}  // namespace

#ifdef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
ae::ObjId BuildEditorMailboxEventBacking(ae::RamDomainStorage& backing) {
  backing = {};
  ae::RamDomainStorage scratch;
  ae::Domain author{scratch};
  auto prefabs = MailboxEventPrefabs::ptr::Create(
      ae::CreateWith{author}.with_id(kMailboxEventPrefabs));
  auto const scope = ae::ObjectScope{kMailboxEventPrefabs, {}, true};
  prefabs->SetObjectScope(scope);
  prefabs->register_scope = AuthorMailboxPrefab<RegisterScopeEvent>(
      author, kRegisterScopePrefab, scope);
  prefabs->register_scope->scope = Scope{};
  prefabs->store_packet = AuthorMailboxPrefab<StorePacketEvent>(
      author, kStorePacketPrefab, scope);
  prefabs->store_packet->record = Record{};
  prefabs->deliver_packet = AuthorMailboxPrefab<DeliverPacketEvent>(
      author, kDeliverPacketPrefab, scope);
  prefabs->deliver_packet->app_id.clear();
  prefabs->deliver_packet->key = Key{};
  SavePersistedObjectGraphToRam(*prefabs, backing);
  return kMailboxEventPrefabs;
}
#endif

struct EditorMailboxService::Impl {
  IByteLink& transport;
  std::filesystem::path store;
  std::string app_id;
  ae::RamDomainStorage storage;
  ae::RamDomainStorage backing;
  std::unique_ptr<OverlayDomainStorage> overlay;
  std::unique_ptr<ae::Domain> domain;
  MailboxEventPrefabs::ptr prefabs;
  MailboxRoot::ptr root;
  std::unique_ptr<update_lab::FileLock> lock;
  bool failed{}, bound{};
  std::uint64_t now{};
  std::map<Key, std::uint64_t> next_send;
  Impl(IByteLink& link, std::filesystem::path directory, std::string app)
      : transport{link}, store{std::move(directory)}, app_id{std::move(app)} {
    lock = std::make_unique<update_lab::FileLock>(store / "mailbox-service.lock");
    if (!lock->acquired()) { failed = true; return; }
    if (!LoadUserStorageFile(storage, store)) { failed = true; return; }
#ifdef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
    BuildEditorMailboxEventBacking(backing);
#else
    InstallEmbeddedDistilledBacking(
        backing, embedded_distilled::shared_editor_mailbox_events::kEmbeddedGraph);
#endif
    overlay = std::make_unique<OverlayDomainStorage>(storage, backing,
        std::set<ae::ObjId>{kMailboxEventPrefabs, kRegisterScopePrefab,
                            kStorePacketPrefab, kDeliverPacketPrefab});
    domain = std::make_unique<ae::Domain>(*overlay);
    ae::DomainGraph graph{domain.get()};
    auto supply = graph.LoadRoot(kMailboxEventPrefabs);
    if (!supply || supply->GetClassId() != MailboxEventPrefabs::kClassId) {
      failed = true;
      return;
    }
    prefabs = MailboxEventPrefabs::ptr{domain.get(), kMailboxEventPrefabs, {},
                                     std::move(supply)};
    if (!prefabs->register_scope.is_valid() || !prefabs->store_packet.is_valid() ||
        !prefabs->deliver_packet.is_valid()) {
      failed = true;
      return;
    }
    if (storage.state.empty()) {
      root = MailboxRoot::ptr::Create(ae::CreateWith{*domain}.with_id(kMailboxRootId));
      InitializeRuntimeNode(*root);
    } else {
      auto held = graph.LoadRoot(kMailboxRootId);
      if (!held || held->GetClassId() != MailboxRoot::kClassId) { failed = true; return; }
      root = MailboxRoot::ptr{domain.get(), kMailboxRootId, {}, held};
    }
    root->SetImmediateEventCompaction(true);
    if (!Persist()) return;
    transport.SetReceiver([this](auto const& source, auto const& bytes) { Incoming(source, bytes); });
    bound = true;
  }
  ~Impl() {
    if (bound) transport.SetReceiver({});
    root.Reset();
    prefabs.Reset();
    domain.reset();
  }
  template <typename EventType>
  ae::ObjPtr<EventType> Instantiate(ae::ObjPtr<EventType> source) {
    auto prefab = source.Load();
    if (!prefab) { failed = true; return {}; }
    auto clone = CloneCanonicalRoot(*domain, *prefab, *domain,
        {.stable_origin = source.id(), .stable_prefab_ids = {source.id()}});
    if (!clone) { failed = true; return {}; }
    auto event = ae::ObjPtr<EventType>{std::move(clone.root)};
    event->SetObjectScope(root->object_scope());
    return event;
  }
  bool Persist() {
    ae::RamDomainStorage snapshot;
    SavePersistedObjectGraphToRam(*root, snapshot);
    if (!SaveUserStorageFile(snapshot, store)) { failed = true; return false; }
    storage = std::move(snapshot);
    return true;
  }
  Scope const* FindScope(ae::ObjId document) const {
    for (auto const& scope : root->scopes)
      if (scope.app_id == app_id && scope.document == document) return &scope;
    return nullptr;
  }
  bool IsMember(Scope const& scope, std::string const& uid) const {
    return std::binary_search(scope.members.begin(), scope.members.end(), uid);
  }
  Record* FindRecord(Key const& key) {
    for (auto& record : root->records)
      if (record.app_id == app_id && record.key == key) return &record;
    return nullptr;
  }
  void Reply(std::string const& destination, Key const& key, Operation operation) {
    Envelope reply; reply.operation = operation; reply.app_id = app_id; reply.key = key;
    (void)SendEnvelope(transport, destination, reply);
  }
  void Incoming(std::string const& source, std::vector<std::uint8_t> const& bytes) {
    if (failed) return;
    Envelope frame;
    if (!Decode(bytes, frame) || frame.app_id != app_id || !frame.key.document.is_valid()) return;
    auto const* scope = FindScope(frame.key.document);
    if (frame.operation == Operation::Register) {
      std::sort(frame.members.begin(), frame.members.end());
      frame.members.erase(std::unique(frame.members.begin(), frame.members.end()), frame.members.end());
      if (frame.host != source || frame.members.empty() ||
          !std::binary_search(frame.members.begin(), frame.members.end(), source) ||
          (scope && scope->host != source) ||
          (scope && !std::includes(frame.members.begin(), frame.members.end(),
                                  scope->members.begin(), scope->members.end()))) {
        Reply(source, frame.key, Operation::Rejected); return;
      }
      Scope proposed{app_id, source, frame.key.document, frame.members};
      if (!scope || *scope != proposed) {
        auto event = Instantiate(prefabs->register_scope);
        if (!event.is_valid()) return;
        event->scope = std::move(proposed); root->Commit(std::move(event));
        if (!Persist()) return;
      }
      return;
    }
    if (!scope || !IsMember(*scope, source)) {
      Reply(source, frame.key, Operation::Rejected); return;
    }
    if (frame.operation == Operation::Put) {
      SharedSyncMessage message;
      if (frame.key.sender != source || !IsMember(*scope, frame.key.recipient) ||
          source == frame.key.recipient ||
          !DeserializeSharedSyncMessage(frame.payload, message) ||
          message.node_id != frame.key.document || message.packet_id != frame.key.packet ||
          static_cast<std::uint8_t>(message.kind) != frame.key.kind) {
        Reply(source, frame.key, Operation::Rejected); return;
      }
      auto* record = FindRecord(frame.key);
      if (record && record->payload != frame.payload) {
        Reply(source, frame.key, Operation::Rejected); return;
      }
      if (!record) {
        auto event = Instantiate(prefabs->store_packet);
        if (!event.is_valid()) return;
        event->record = {app_id, frame.key, frame.payload, false};
        root->Commit(std::move(event));
        if (!Persist()) return;
        record = FindRecord(frame.key);
      }
      Reply(source, frame.key, record->delivered ? Operation::Delivered : Operation::Stored);
    } else if (frame.operation == Operation::Receipt) {
      auto* record = FindRecord(frame.key);
      if (!record || record->key.recipient != source) {
        Reply(source, frame.key, Operation::Rejected); return;
      }
      if (!record->delivered) {
        auto event = Instantiate(prefabs->deliver_packet);
        if (!event.is_valid()) return;
        event->app_id = app_id; event->key = frame.key;
        root->Commit(std::move(event));
        if (!Persist()) return;
      }
      // Root compaction may rematerialize reflected vectors; retain the
      // value-owned delivery key rather than a pre-commit element pointer.
      Reply(frame.key.sender, frame.key, Operation::Delivered);
    } else if (frame.operation == Operation::Poll) {
      for (auto const& record : root->records) {
        if (record.app_id != app_id || record.key.document != frame.key.document) continue;
        if (record.key.sender == source)
          Reply(source, record.key, record.delivered ? Operation::Delivered : Operation::Stored);
        if (record.key.recipient == source && !record.delivered) next_send[record.key] = 0;
      }
    }
  }
  void Service(std::uint64_t timestamp) {
    now = timestamp;
    if (failed) return;
    for (auto const& record : root->records) {
      if (record.app_id != app_id || record.delivered || now < next_send[record.key]) continue;
      Envelope frame; frame.operation = Operation::Relay; frame.app_id = app_id;
      frame.key = record.key; frame.payload = record.payload;
      if (SendEnvelope(transport, record.key.recipient, frame)) next_send[record.key] = now + kRetry;
    }
  }
};

EditorMailboxService::EditorMailboxService(IByteLink& transport,
    std::filesystem::path store, std::string app_id)
    : impl_{std::make_unique<Impl>(transport, std::move(store), std::move(app_id))} {}
EditorMailboxService::~EditorMailboxService() = default;
void EditorMailboxService::Service(std::uint64_t now) { impl_->Service(now); }
bool EditorMailboxService::failed() const { return impl_->failed; }
MailboxStats EditorMailboxService::Stats() const {
  MailboxStats result;
  if (!impl_->root.is_valid()) return result;
  for (auto const& record : impl_->root->records) {
    ++result.stored;
    if (record.delivered) ++result.delivered; else ++result.pending;
  }
  return result;
}

struct EditorMailboxClient::Impl {
  IByteLink& direct;
  IByteLink& transport;
  std::string uid, service, app_id, host;
  std::vector<std::string> members;
  ae::ObjId document;
  ApplyDelivery apply;
  std::function<void()> changed;
  Receiver receiver;
  std::uint64_t now{}, next_poll{}, next_register{};
  std::set<Key> stored, delivered;
  Impl(IByteLink& ordinary, IByteLink& native, std::string local,
       std::string remote, ApplyDelivery accept, std::function<void()> callback,
       std::string app)
      : direct{ordinary}, transport{native}, uid{std::move(local)},
        service{std::move(remote)}, app_id{std::move(app)},
        apply{std::move(accept)}, changed{std::move(callback)} {
    direct.SetReceiver([this](auto const& source, auto const& bytes) {
      if (receiver) receiver(source, bytes);
    });
  }
  ~Impl() { direct.SetReceiver({}); }
  bool OnBytes(std::string const& source, std::vector<std::uint8_t> const& bytes) {
    Envelope frame;
    if (!Decode(bytes, frame)) return false;
    if (source != service || frame.app_id != app_id || frame.key.document != document) return true;
    if (frame.operation == Operation::Stored || frame.operation == Operation::Delivered) {
      if (frame.key.sender != uid) return true;
      bool updated = stored.insert(frame.key).second;
      if (frame.operation == Operation::Delivered)
        updated = delivered.insert(frame.key).second || updated;
      if (updated && changed) changed();
    } else if (frame.operation == Operation::Relay) {
      if (frame.key.recipient != uid || !receiver || !apply) return true;
      SharedSyncMessage message;
      if (!DeserializeSharedSyncMessage(frame.payload, message) ||
          message.node_id != document || message.packet_id != frame.key.packet ||
          static_cast<std::uint8_t>(message.kind) != frame.key.kind) return true;
      if (apply(frame.key.sender, frame.payload, receiver)) {
        Envelope receipt; receipt.operation = Operation::Receipt;
        receipt.app_id = app_id; receipt.key = frame.key;
        (void)SendEnvelope(transport, service, receipt);
      }
    }
    return true;
  }
};
EditorMailboxClient::EditorMailboxClient(IByteLink& direct, IByteLink& transport,
    std::string uid, std::string service, ApplyDelivery apply,
    std::function<void()> changed, std::string app_id)
    : impl_{std::make_unique<Impl>(direct, transport, std::move(uid),
          std::move(service), std::move(apply), std::move(changed), std::move(app_id))} {}
EditorMailboxClient::~EditorMailboxClient() = default;
void EditorMailboxClient::SetReceiver(Receiver receiver) { impl_->receiver = std::move(receiver); }
bool EditorMailboxClient::Send(std::string const& destination,
                              std::vector<std::uint8_t> const& bytes) {
  bool const direct = impl_->direct.Send(destination, bytes);
  SharedSyncMessage message;
  if (!DeserializeSharedSyncMessage(bytes, message) ||
      message.node_id != impl_->document) return direct;
  Envelope frame; frame.operation = Operation::Put; frame.app_id = impl_->app_id;
  frame.key = {message.node_id, message.packet_id, impl_->uid, destination,
                static_cast<std::uint8_t>(message.kind)};
  frame.payload = bytes;
  bool const queued = SendEnvelope(impl_->transport, impl_->service, frame);
  return direct || queued;
}
LinkAvailability EditorMailboxClient::Availability(std::string const&) const {
  return LinkAvailability::Unknown;
}
void EditorMailboxClient::SetScope(ae::ObjId document, std::string host,
                                  std::vector<std::string> members) {
  std::sort(members.begin(), members.end());
  members.erase(std::unique(members.begin(), members.end()), members.end());
  if (impl_->document != document || impl_->host != host || impl_->members != members) {
    impl_->document = document; impl_->host = std::move(host);
    impl_->members = std::move(members); impl_->next_register = impl_->next_poll = 0;
  }
}
bool EditorMailboxClient::OnBytes(std::string const& source,
                                 std::vector<std::uint8_t> const& bytes) {
  return impl_->OnBytes(source, bytes);
}
void EditorMailboxClient::Service(std::uint64_t now) {
  impl_->now = now;
  if (!impl_->document.is_valid()) return;
  if (impl_->host == impl_->uid && now >= impl_->next_register) {
    Envelope frame; frame.operation = Operation::Register; frame.app_id = impl_->app_id;
    frame.key.document = impl_->document; frame.host = impl_->host;
    frame.members = impl_->members;
    if (SendEnvelope(impl_->transport, impl_->service, frame)) impl_->next_register = now + kRetry;
  }
  if (now >= impl_->next_poll) {
    Envelope frame; frame.operation = Operation::Poll; frame.app_id = impl_->app_id;
    frame.key.document = impl_->document;
    if (SendEnvelope(impl_->transport, impl_->service, frame)) impl_->next_poll = now + kRetry;
  }
}
MailboxStats EditorMailboxClient::Stats() const {
  MailboxStats result;
  for (auto const& key : impl_->stored)
    if (key.kind != static_cast<std::uint8_t>(SharedSyncKind::Ack)) ++result.stored;
  for (auto const& key : impl_->delivered)
    if (key.kind != static_cast<std::uint8_t>(SharedSyncKind::Ack)) ++result.delivered;
  result.pending = result.stored - result.delivered;
  return result;
}
}  // namespace apptraverse::example::shared_editor
