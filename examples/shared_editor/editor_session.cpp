#include "editor_session.h"
#include "editor_model.h"
#include "editor_mailbox.h"
#include "editor_transfer.h"
#include "editor_push.h"
#include "editor_push_local.h"
#include "editor_endpoint.h"
#include "android/native/editor_input_audit.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <deque>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include <utility>
#include <variant>

#include "aether-miscpp/serialization/binary_archive.h"
#include "apptraverse/client_local_state.h"
#include "apptraverse/closed_event_graph.h"
#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_sync.h"
#include "apptraverse/single_file_user_storage.h"
#include "../update_lab/wire.h"

#ifndef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
#include "generated/editor_session_event_supply.h"
#endif

namespace apptraverse::example::shared_editor {
namespace {
constexpr ae::ObjId kSessionId{0x7e000001};
class SessionStateEvent;
class SessionRoot : public NodeFor<SessionRoot, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::EditorReplicaLocal",
                           SessionRoot, ClientLocalState, 0)
 protected:
  SessionRoot() = default;
 public:
  explicit SessionRoot(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(endpoint), AE_MMBR(document), AE_MMBR(joining_host),
                    AE_MMBR(expected), AE_MMBR(undo), AE_MMBR(redo),
                    AE_MMBR(account_token), AE_MMBR(account_email), AE_MMBR(invitation))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, endpoint, document, joining_host, expected, undo, redo,
       account_token, account_email, invitation);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, endpoint, document, joining_host, expected, undo, redo,
       account_token, account_email, invitation);
  }
  void Apply(SessionStateEvent const& event);
  using ClientLocalState::CommitLocal;
  std::string endpoint, joining_host;
  Document::ptr document;
  ae::ObjId expected;
  std::vector<ae::ObjId> undo, redo;
  // Private endpoint-bound replica state; never included in EditorView or
  // portable document export. Credentials arrive through runtime capability.
  std::string account_token, account_email, invitation;
};
class SessionStateEvent : public EventFor<SessionRoot, SessionStateEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::EditorReplicaLocalEvent",
                           SessionStateEvent, Event, 0)
 protected:
  SessionStateEvent() = default;
 public:
  explicit SessionStateEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(document), AE_MMBR(joining_host), AE_MMBR(expected),
                    AE_MMBR(undo), AE_MMBR(redo), AE_MMBR(account_token),
                    AE_MMBR(account_email), AE_MMBR(invitation))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, document, joining_host, expected, undo, redo,
       account_token, account_email, invitation);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, document, joining_host, expected, undo, redo,
       account_token, account_email, invitation);
  }
  Document::ptr document;
  std::string joining_host;
  ae::ObjId expected;
  std::vector<ae::ObjId> undo, redo;
  std::string account_token, account_email, invitation;
};
void SessionRoot::Apply(SessionStateEvent const& event) {
  document = event.document; joining_host = event.joining_host;
  expected = event.expected; undo = event.undo; redo = event.redo;
  account_token = event.account_token; account_email = event.account_email;
  invitation = event.invitation;
  NoteMaterializedChange();
}
APPTRAVERSE_REGISTER(SessionRoot);
APPTRAVERSE_REGISTER(SessionStateEvent);

bool MarkNodeHistory(Node& node, ae::ObjectScope scope) {
  node.SetObjectScope(scope);
  if (node.base.is_valid()) {
    auto base = node.base.Load();
    if (!base) return false;
    base->SetObjectScope(scope);
  }
  for (auto& record : node.journal) {
    auto event = record.event.Load();
    if (!event) return false;
    event->SetObjectScope(scope);
  }
  return true;
}

// SharedSync's delivery nodes are reached through a LOCAL edge on Document.
// Assign their history to the replica's installation scope as well. The
// descriptor linked by a peer still belongs to the portable document graph.
bool MarkDeliveryHistory(SharedNodeLocalState& delivery, ae::ObjectScope scope) {
  if (!MarkNodeHistory(delivery, scope)) return false;
  for (auto& record : delivery.journal) {
    auto event = record.event.Load();
    if (event && event->GetClassId() == AddSharedPeerStateEvent::kClassId) {
      auto peer = static_cast<AddSharedPeerStateEvent&>(*event).peer.Load();
      if (!peer || !MarkNodeHistory(*peer, scope)) return false;
    }
  }
  return true;
}

bool MarkDocumentUser(Document& document) {
  auto const scope = ae::ObjectScope{document.obj_id, {}, false};
  if (!MarkNodeHistory(document, scope)) return false;
  for (auto& link : document.links) {
    auto descriptor = link.Load();
    if (!descriptor || !MarkNodeHistory(*descriptor, scope)) return false;
  }
  auto base = document.base.Load();
  if (!base || base->GetClassId() != Document::kClassId) return false;
  for (auto& link : base.as<Document>()->links) {
    auto descriptor = link.Load();
    if (!descriptor || !MarkNodeHistory(*descriptor, scope)) return false;
  }
  return true;
}

bool MarkDocumentDeliveryLocal(Document& document, ae::ObjectScope scope) {
  auto delivery = document.local_state.Load();
  if (!delivery || !MarkDeliveryHistory(*delivery, scope)) return false;
  for (auto& link : delivery->peers) {
    auto peer = link.Load();
    if (!peer || !MarkNodeHistory(*peer, scope)) return false;
  }
  if (delivery->base.is_valid()) {
    auto base = delivery->base.Load();
    if (!base || base->GetClassId() != SharedNodeLocalState::kClassId) return false;
    for (auto& link : base.as<SharedNodeLocalState>()->peers) {
      auto peer = link.Load();
      if (!peer || !MarkNodeHistory(*peer, scope)) return false;
    }
  }
  return true;
}

void SplitReplicaCheckpoint(ae::RamDomainStorage& checkpoint,
                            ae::RamDomainStorage& user,
                            ae::RamDomainStorage& local) {
  user = {};
  local = {};
  for (auto& [id, layers] : checkpoint.state) {
    auto scope = checkpoint.ReadObjectScope(id);
    auto& destination = scope && scope->root_id == kSessionId ? local : user;
    destination.state.emplace(id, std::move(layers));
    if (scope) destination.object_scopes.emplace(id, *scope);
  }
}

class SessionEventPrefabs final : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::shared_editor::SessionEventPrefabs",
      SessionEventPrefabs, ae::Obj, 0)
 protected:
  SessionEventPrefabs() = default;

 public:
  explicit SessionEventPrefabs(ae::ObjProp prop) : Obj{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(state), AE_MMBR(replace), AE_MMBR(set_edit_enabled),
                    AE_MMBR(admit_peer), AE_MMBR(crash))
  template <typename Archive>
  void Load(ae::Version<0>, Archive& archive) {
    archive(base_, state, replace, set_edit_enabled, admit_peer, crash);
  }
  template <typename Archive>
  void Save(ae::Version<0>, Archive& archive) const {
    archive(base_, state, replace, set_edit_enabled, admit_peer, crash);
  }

  SessionStateEvent::ptr state;
  ReplaceEvent::ptr replace;
  SetEditEnabledEvent::ptr set_edit_enabled;
  AdmitEditorPeerEvent::ptr admit_peer;
  CrashDocumentEvent::ptr crash;
};
APPTRAVERSE_REGISTER(SessionEventPrefabs);

constexpr ae::ObjId kSessionPrefabs{0x7e001000};
constexpr ae::ObjId kReplacePrefab{0x7e001002};
constexpr ae::ObjId kSetEditEnabledPrefab{0x7e001003};
constexpr ae::ObjId kAdmitPeerPrefab{0x7e001004};
constexpr ae::ObjId kCrashDocumentPrefab{0x7e001005};
constexpr std::array kDocumentEventOrigins{
    std::pair{ReplaceEvent::kClassId, kReplacePrefab},
    std::pair{SetEditEnabledEvent::kClassId, kSetEditEnabledPrefab},
    std::pair{AdmitEditorPeerEvent::kClassId, kAdmitPeerPrefab},
};

ae::ObjId DocumentEventOrigin(std::uint32_t type) {
  auto const found = std::find_if(kDocumentEventOrigins.begin(),
      kDocumentEventOrigins.end(), [type](auto const& entry) {
        return entry.first == type;
      });
  return found == kDocumentEventOrigins.end() ? ae::ObjId{} : found->second;
}

#ifdef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
template <class T>
typename T::ptr AuthorSessionEventPrefab(SessionEventPrefabs& catalog,
                                         ae::ObjId id) {
  auto event = T::ptr::Create(ae::CreateWith{*catalog.domain}.with_id(id));
  event->SetObjectScope({id, catalog.obj_id, true});
  event.SetFlags(event.flags() | ae::ObjFlags::kUnloadedByDefault);
  return event;
}

void AuthorSessionEventPrefabs(ae::RamDomainStorage& backing) {
  backing = {};
  ae::RamDomainStorage scratch;
  ae::Domain author{scratch};
  auto prefabs = SessionEventPrefabs::ptr::Create(
      ae::CreateWith{author}.with_id(kSessionPrefabs));
  prefabs->state = AuthorSessionEventPrefab<SessionStateEvent>(
      *prefabs, ae::ObjId{0x7e001001});
  prefabs->replace = AuthorSessionEventPrefab<ReplaceEvent>(
      *prefabs, kReplacePrefab);
  prefabs->set_edit_enabled = AuthorSessionEventPrefab<SetEditEnabledEvent>(
      *prefabs, kSetEditEnabledPrefab);
  prefabs->admit_peer = AuthorSessionEventPrefab<AdmitEditorPeerEvent>(
      *prefabs, kAdmitPeerPrefab);
  prefabs->crash = AuthorSessionEventPrefab<CrashDocumentEvent>(
      *prefabs, kCrashDocumentPrefab);
  prefabs->replace->anchor = {};
  prefabs->replace->erased.clear();
  prefabs->replace->inserted.clear();
  prefabs->replace->lamport = 0;
  prefabs->replace->author_uid.clear();
  prefabs->set_edit_enabled->target = {};
  prefabs->set_edit_enabled->author_uid.clear();
  prefabs->set_edit_enabled->enabled = true;
  prefabs->set_edit_enabled->lamport = 0;
  prefabs->admit_peer->link = {};
  prefabs->admit_peer->name.clear();
  prefabs->state->document = {};
  prefabs->state->joining_host.clear();
  prefabs->state->expected = {};
  prefabs->state->undo.clear();
  prefabs->state->redo.clear();
  prefabs->state->account_token.clear();
  prefabs->state->account_email.clear();
  prefabs->state->invitation.clear();

  prefabs->SetObjectScope({kSessionPrefabs, {}, true});
  SavePersistedObjectGraphToRam(*prefabs, backing);
}
#endif

void InstallSessionEventBacking(ae::RamDomainStorage& backing) {
#ifdef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
  AuthorSessionEventPrefabs(backing);
#else
  backing = {};
  InstallEmbeddedDistilledBacking(
      backing, embedded_distilled::shared_editor_session_events::kEmbeddedGraph);
#endif
}

bool AddAuthoredOrigin(SharedGraphSnapshot& snapshot,
                       ae::RamDomainStorage const& backing, ae::ObjId origin) {
  auto const prefab = backing.state.find(origin);
  if (prefab == backing.state.end() || !backing.IsConstantObject(origin))
    return false;
  snapshot.layers.try_emplace(origin, prefab->second);
  return true;
}

bool AddDocumentEventOrigins(SharedGraphSnapshot& snapshot,
                             ae::RamDomainStorage const& backing) {
  if (snapshot.layers.contains(kSessionPrefabs) ||
      snapshot.layers.contains(kCrashDocumentPrefab)) return false;
  for (auto const& entry : kDocumentEventOrigins) {
    if (snapshot.layers.contains(entry.second)) return false;
  }
  ae::RamDomainStorage incoming;
  incoming.state = snapshot.layers;
  std::vector<StoredClassChainInfo> chains;
  if (!ValidateStoredClassChains(incoming, &chains)) return false;
  ae::Domain isolated{incoming};
  ae::DomainGraph graph{&isolated, ae::GraphSerializationScope::NetworkShared};
  for (auto const& chain : chains) {
    auto const object = graph.LoadRoot(chain.obj_id);
    if (!object) return false;
    auto const type = chain.most_derived_class_id;
    if (type == CrashDocumentEvent::kClassId) return false;
    auto const origin = DocumentEventOrigin(type);
    if (object->origin_id() != origin) return false;
    if (origin.is_valid() && !AddAuthoredOrigin(snapshot, backing, origin))
      return false;
  }
  return true;
}

enum class Kind : std::uint8_t { Sync = 1, Discover, Offer, Join, Caret, Denied };
struct Frame {
  std::uint32_t protocol{0x45444931};
  Kind kind{Kind::Sync};
  ae::ObjId document, request;
  std::string name, authorization;
  std::uint64_t sequence{};
  CaretAnchor start, end;
  std::vector<std::uint8_t> payload;
  AE_REFLECT_MEMBERS(protocol, kind, document, request, name, authorization, sequence, start,
                     end, payload)
};

bool Encode(Frame const& frame, std::vector<std::uint8_t>& bytes) {
  ae::seri::BinaryVectorBuffer buffer{bytes};
  ae::seri::BinaryArchive archive{buffer};
  return archive.Save(frame).IsOk();
}
bool Decode(std::vector<std::uint8_t> const& bytes, Frame& frame) {
  auto copy = bytes;
  ae::seri::BinaryVectorBuffer buffer{copy};
  ae::seri::BinaryArchive archive{buffer};
  return archive.Load(frame).IsOk() &&
         archive.buffer().read_position() == copy.size() &&
         frame.protocol == 0x45444931 && frame.kind >= Kind::Sync &&
         frame.kind <= Kind::Denied && frame.name.size() <= 256 && frame.authorization.size() <= 128;
}

// Application routing shares the existing transport. Graph/Event payloads
// remain the unmodified native SharedSync messages; carets have no journal.
class EditorLink final : public IByteLink {
 public:
  using Incoming = std::function<void(std::string const&, Frame const&)>;
  using Accept = std::function<bool(std::string const&,
                                     std::vector<std::uint8_t> const&)>;
  EditorLink(IByteLink& transport, Incoming incoming, Accept accept, Accept control)
      : transport_{transport}, incoming_{std::move(incoming)},
        accept_{std::move(accept)}, control_{std::move(control)} {
    transport_.SetReceiver([this](auto const& source, auto const& bytes) {
      if (control_ && control_(source, bytes)) return;
      Frame frame;
      if (!Decode(bytes, frame)) return;
      if (frame.kind == Kind::Sync) {
        if (receiver_ && accept_(source, frame.payload))
          receiver_(source, frame.payload);
      } else incoming_(source, frame);
    });
  }
  ~EditorLink() override { transport_.SetReceiver({}); }
  void SetReceiver(Receiver receiver) override { receiver_ = std::move(receiver); }
  bool Send(std::string const& destination,
            std::vector<std::uint8_t> const& bytes) override {
    Frame frame;
    frame.payload = bytes;
    return SendFrame(destination, frame);
  }
  LinkAvailability Availability(std::string const& destination) const override {
    return transport_.Availability(destination);
  }
  bool SendFrame(std::string const& destination, Frame const& frame) {
    std::vector<std::uint8_t> bytes;
    return Encode(frame, bytes) && transport_.Send(destination, bytes);
  }
 private:
  IByteLink& transport_;
  Incoming incoming_;
  Accept accept_;
  Accept control_;
  Receiver receiver_;
};

struct Observation {
  std::vector<std::uint32_t> scalars;
  std::vector<AtomId> ids;
};
struct RemoteCaret {
  CaretAnchor start, end;
  ae::ObjId incarnation;
  std::uint64_t sequence{}, seen{};
};
// Local commits and native pending packets do not depend on SDK readiness.
// This link binds the real transport later; it never fabricates a delivery.
class DeferredLink final : public IByteLink {
 public:
  void Bind(IByteLink* target) {
    if (target_) target_->SetReceiver({});
    target_ = target;
    if (target_) target_->SetReceiver(receiver_);
  }
  void SetReceiver(Receiver receiver) override {
    receiver_ = std::move(receiver);
    if (target_) target_->SetReceiver(receiver_);
  }
  bool Send(std::string const& destination, std::vector<std::uint8_t> const& bytes) override {
    return target_ && target_->Send(destination, bytes);
  }
  LinkAvailability Availability(std::string const& destination) const override {
    return target_ ? target_->Availability(destination) : LinkAvailability::Unknown;
  }
 private:
  IByteLink* target_{};
  Receiver receiver_;
};
}  // namespace

#ifdef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
ae::ObjId BuildEditorSessionEventBacking(ae::RamDomainStorage& backing) {
  EnsureEditorRegistration();
  EnsureClientLocalStateRegistration();
  AuthorSessionEventPrefabs(backing);
  return kSessionPrefabs;
}
#endif

bool ValidateEditorUserGraph(SharedGraphSnapshot const& snapshot) {
  if (snapshot.layers.contains(kSessionPrefabs) ||
      snapshot.layers.contains(kCrashDocumentPrefab)) return false;
  ae::RamDomainStorage supply;
  InstallSessionEventBacking(supply);
  SharedEventOrigins origins;
  for (auto const& [type, id] : kDocumentEventOrigins) {
    auto const found = supply.state.find(id);
    if (found == supply.state.end() || !found->second ||
        !found->second->contains(type) || !supply.IsConstantObject(id)) return false;
    origins.emplace(type, id);
  }
  for (auto const& [id, layers] : snapshot.layers) {
    if (layers && layers->contains(CrashDocumentEvent::kClassId)) return false;
  }
  return ValidateSharedGraphSnapshot(snapshot, Document::kClassId, origins);
}

struct EditorSession::Impl {
  Impl(std::filesystem::path directory, std::string user_name, Changed changed,
       PrepareProfile prepare, FlushProfile flush, AdaptersFactory factory)
      : profile{std::move(directory)}, name{std::move(user_name)},
        changed{std::move(changed)}, prepare{std::move(prepare)},
        flush{std::move(flush)}, factory{std::move(factory)},
        proxy{[this](ModelObjectProxy::ModelWork work) {
          Enqueue(std::move(work));
        }} {
    if (name.empty()) name = "Editor";
    view.status = "Starting connection...";
  }

  std::filesystem::path profile, replica_store;
  std::string name, status{"Starting connection..."}, joining_host, mailbox_uid;
  std::string accounts_uid, account_token, account_email, account_status{"Sign in to collaborate"};
  std::string local_uid;
  std::string push_uid;
  std::unique_ptr<EditorPush> push;
  std::unique_ptr<EditorPushLocal> push_local;
  bool push_busy{};
  std::uint64_t push_generation{},next_push{};
  std::set<std::string> push_targets;
  struct DebugUpload {
    EditorDebugRecord record;
    std::function<void(bool)> done;
    std::uint64_t next{},delay{1000000},generation{};
    bool sending{};
  };
  std::map<std::string,DebugUpload> debug_uploads;
  std::uint64_t debug_generation{};
  EditorTelemetryBuild telemetry_build;
  std::uint64_t telemetry_generation{},next_enrollment{};
  bool enrollment_busy{},telemetry_enrolled{};
  std::string invitation, admission_grant, public_invite;
  bool signed_in{}, account_busy{}, creating{}, claiming{}, local_editing_allowed{}, account_validated{};
  bool offline_audit{};
  std::set<std::string> pending_admissions;
  EditorAccountsFactory accounts_factory;
  GoogleBrowserOptions google_options;
  struct GoogleCallbackGate{std::mutex mutex;Impl* owner{};};
  std::shared_ptr<GoogleCallbackGate> google_callback_gate=std::make_shared<GoogleCallbackGate>();
  std::thread google_worker;
  std::atomic<bool> cancel_google{};
  bool google_pending{};
  std::uint64_t google_generation{};
  Changed changed;
  PrepareProfile prepare;
  FlushProfile flush;
  AdaptersFactory factory;
  FaultRecorder fault_recorder;
  std::uint64_t diagnostic_sequence{};
  bool recording_apply{};
  mutable std::mutex view_mutex;
  EditorView view;
  std::mutex lifecycle_mutex, commands_mutex;
  struct NativeInput {
    std::uint64_t revision;
    std::uint64_t sequence{};
    std::optional<std::string> text;
    std::optional<std::pair<std::uint64_t, std::uint64_t>> caret;
  };
  struct Command {
    std::variant<ModelObjectProxy::ModelWork, NativeInput> work;
    std::function<void()> reject;
  };
  std::deque<Command> commands;
  std::deque<std::function<void()>> local_commands;
  bool batch_native_input{};
  bool accepting{}, dirty{true}, failed{}, finished{};
  std::atomic<bool> stopping{};
  std::thread thread;
  ModelObjectProxy proxy;
  ae::RamDomainStorage user_storage, local_storage, backing;
  std::unique_ptr<ClientLocalDomainStorage> ownership_storage;
  std::unique_ptr<OverlayDomainStorage> model_storage;
  std::unique_ptr<ae::Domain> domain;
  SessionEventPrefabs::ptr prefabs;
  SessionRoot::ptr root;
  Document::ptr document;
  std::unique_ptr<ConnectionRuntime> connection;
  IConnectionTransport* native{};
  std::unique_ptr<EditorLink> link;
  std::unique_ptr<EditorMailboxClient> mailbox;
  std::unique_ptr<IEditorAccounts> accounts;
  std::unique_ptr<update_lab::FileLock> profile_lock, replica_lock;
  std::unique_ptr<SharedSyncRuntime> sync;
  std::unique_ptr<DeferredLink> deferred;
  bool networking_ready{};
  std::uint64_t next_connection{}, retry_delay{250000};
  ae::ObjId expected, join_request, incarnation;
  std::uint64_t now{}, next_join{}, next_caret{}, caret_sequence{}, revision{}, edit_sequence{};
  std::map<std::string, ae::ObjId> offers;
  std::map<std::string, std::set<ae::ObjId>> admitted_requests;
  std::map<std::string, RemoteCaret> carets;
  std::map<std::string, std::uint64_t> sent_caret;
  std::map<std::uint64_t, Observation> observations;
  std::vector<ae::ObjId> undo, redo;
  CaretAnchor local_start, local_end;
  bool caret_set{};

  std::string const& Uid() const { return local_uid; }
  void Status(std::string value) { status = std::move(value); dirty = true; }
  void Error(std::string value) {
    failed = true; Status(std::move(value)); RejectCommands(); CancelDebugUploads();
  }
  template <class T>
  ae::ObjPtr<T> InstantiateEvent(ae::ObjPtr<T> const& source) {
    auto lazy = source;
    auto loaded = lazy.Load();
    if (!loaded) {
      Error("Could not load the editor event prefab");
      return {};
    }
    auto result = CloneCanonicalRoot(*domain, *loaded, *domain,
        {.stable_origin = source.id(), .stable_prefab_ids = {source.id()}});
    if (!result) {
      Error("Could not clone the editor event prefab");
      return {};
    }
    return ae::ObjPtr<T>{std::move(result.root)};
  }
  bool Member(std::string const& uid) const {
    return document.is_valid() && std::any_of(
        document->members.begin(), document->members.end(),
        [&](auto const& member) { return member.uid == uid; });
  }
  bool Persist() {
    if (!root.is_valid()) return false;
    if (root->document.id() != document.id() || root->joining_host != joining_host ||
        root->expected != expected || root->undo != undo || root->redo != redo ||
        root->account_token != account_token || root->account_email != account_email ||
        root->invitation != invitation) {
      auto event = InstantiateEvent(prefabs->state);
      if (!event.is_valid()) return false;
      event->document = document; event->joining_host = joining_host;
      event->expected = expected; event->undo = undo; event->redo = redo;
      event->account_token = account_token; event->account_email = account_email;
      event->invitation = invitation;
      root->CommitLocal(std::move(event));
    }
    if (document.is_valid() &&
        (!MarkDocumentUser(*document) ||
         !MarkDocumentDeliveryLocal(*document, root->object_scope())))
      return false;
    // Both durable ownership layers must move forward together before a
    // received Event is acknowledged. This native file is a private checkpoint.
    ae::RamDomainStorage checkpoint;
    SavePersistedObjectGraphToRam(*root, checkpoint);
    if (!SaveUserStorageFile(checkpoint, EditorReplicaCheckpointDirectory(replica_store)))
      return false;
    // A browser's native file write reaches MEMFS first. SharedSync's durable
    // acceptance/ACK must wait for the supplied asynchronous IDBFS completion.
    if (flush && !flush()) return false;
    SplitReplicaCheckpoint(checkpoint, user_storage, local_storage);
    EDITOR_TELE_INFO(EditorReplicaCheckpoint,"Replica checkpoint accepted");
    return true;
  }
  bool CaptureDiagnosticIngress(Document const& target, Event const& event,
                                EditorDebugRecord& record) {
    SharedGraphSnapshot before;
    auto const type = event.GetClassId();
    auto const origin = type == CrashDocumentEvent::kClassId
        ? kCrashDocumentPrefab : DocumentEventOrigin(type);
    if (!origin.is_valid() || event.origin_id() != origin ||
        !CaptureSharedGraph(target, before) ||
        !AddDocumentEventOrigins(before, backing) ||
        !AddAuthoredOrigin(before, backing, origin) ||
        !ValidateSharedGraphSnapshot(before, Document::kClassId)) return false;
    // Replay loads the complete document graph before the standalone Event.
    // The document graph carries the local constants needed by both snapshots.
    ae::seri::BinaryVectorBuffer buffer{record.before};
    ae::seri::BinaryArchive archive{buffer};
    return !archive.Save(before).IsErr() &&
           SerializeSharedGraph(event, record.event_or_publication);
  }
  void Observe() {
    document->before_apply=[this](Document const& target,Event const& event){
      if(!fault_recorder||recording_apply)return;
      recording_apply=true;
      EditorDebugRecord record;record.id=NewEditorDebugId();record.source="model-event";
      record.scenario="native-document-before-apply";record.target=target.obj_id;record.sequence=++diagnostic_sequence;
      bool saved = CaptureDiagnosticIngress(target, event, record) &&
                   fault_recorder(record);
      recording_apply=false;
      if(!saved)Status("Could not record native model ingress");
    };
    document->BindMaterializedChangeNotifier(this, [](void* owner, Node&) {
      static_cast<Impl*>(owner)->dirty = true;
    });
    dirty = true;
  }
  void CrashModel(){
    if(!document.is_valid()||!fault_recorder||recording_apply)return;
    if(!Persist()){Status("Could not checkpoint before the model fault");return;}
    auto event = InstantiateEvent(prefabs->crash);
    if (!event) return;
    EditorDebugRecord record;record.id=NewEditorDebugId();record.source="model-event";
    record.scenario="local-model-apply-fault";record.failure="Intentional Document Apply abort";
    record.target=document.id();record.sequence=++diagnostic_sequence;
    recording_apply=true;
    bool saved = CaptureDiagnosticIngress(*document, *event, record) &&
                 fault_recorder(record);
    if(!saved){recording_apply=false;Status("Could not store the model fault ingress");return;}
    // Deliberate local diagnostics never enter SharedSync or another replica.
    document->ArmLocalCrashForDiagnostics();document->Commit(event);
    recording_apply=false;
  }
  void Authenticate(bool create, std::string email, std::string password) {
    if (!accounts || account_busy) {
      std::fill(password.begin(), password.end(), '\0');
      account_status = accounts ? "Account request pending" : "Account service is not configured";
      dirty = true; return;
    }
    std::transform(email.begin(), email.end(), email.begin(), [](unsigned char c) {
      return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : static_cast<char>(c);
    });
    if (document.is_valid() && !account_email.empty() && email != account_email) {
      std::fill(password.begin(), password.end(), '\0');
      account_status = "Sign in with this replica's account"; dirty = true; return;
    }
    account_busy = true; account_status = "Signing in..."; dirty = true;
    accounts->Authenticate(create, email, std::move(password),
        [this, email](AccountResult result) {
          account_busy = false;
          if (!result.ok) { account_status = result.error; dirty = true; return; }
          account_token = std::move(result.value); account_email = email;
          signed_in = account_validated = true; local_editing_allowed = false; account_status = "Signed in";
          if (!Persist()) Error("Could not store account session");
          BindAuthorizedLink();
          dirty = true;
        });
  }
  void SignOut() {
    ++push_generation; push_busy = false;
    cancel_google.store(true); ++google_generation; google_pending = false;
    if(google_options.cancel_interactive)google_options.cancel_interactive();
    std::fill(account_token.begin(), account_token.end(), '\0');
    account_token.clear(); signed_in = account_validated = false;
    local_editing_allowed = false;
    if (deferred) deferred->Bind(nullptr);
    account_status = "Signed out"; public_invite.clear();
    if (!Persist()) Error("Could not store account sign-out");
    dirty = true;
  }
  void Google(bool link_account) {
    if (account_busy || google_pending) return;
    if (!accounts) {
      account_status = "Account service is not configured"; dirty = true; return;
    }
    if (!google_options.interactive &&
        (google_options.python.empty() || google_options.helper.empty())) {
      account_status = "Google browser helper is not configured"; dirty = true; return;
    }
    if (link_account && !signed_in) {
      account_status = "Sign in normally before linking Google"; dirty = true; return;
    }
    if (google_worker.joinable()) google_worker.join();
    cancel_google.store(false); google_pending = account_busy = true;
    auto const generation = ++google_generation;
    account_status = link_account ? "Linking Google account..." : "Opening Google sign-in...";
    dirty = true;
    accounts->GooglePublicConfigFor(google_options.type,[this, link_account, generation](AccountResult published) {
      if (generation != google_generation) return;
      auto client_id = published.ok ? PublishedGoogleClient(published.value,google_options.type) : std::string{};
      if (client_id.empty()) {
        google_pending = account_busy = false;
        account_status = published.ok ? "Google sign-in is not configured for this platform by the application owner" : published.error;
        dirty = true; return;
      }
      google_options.client_id = std::move(client_id);
    accounts->GoogleChallengeFor(google_options.type,link_account, account_token,
        [this, link_account, generation](AccountResult challenge) {
          if (generation != google_generation) return;
          if (!challenge.ok) {
            google_pending = account_busy = false; account_status = challenge.error; dirty = true; return;
          }
          auto const nonce = std::move(challenge.value);
          auto const options = google_options;
          auto completed=[gate=std::weak_ptr<GoogleCallbackGate>{google_callback_gate},nonce,link_account,generation](GoogleBrowserResult result){
            auto lifetime=gate.lock();if(!lifetime){std::fill(result.proof.begin(),result.proof.end(),'\0');return;}
            std::lock_guard lock{lifetime->mutex};
            if(lifetime->owner)lifetime->owner->CompleteGoogle(nonce,link_account,generation,std::move(result));
            else std::fill(result.proof.begin(),result.proof.end(),'\0');
          };
          if(options.interactive){options.interactive(options.client_id,nonce,std::move(completed));return;}
          google_worker = std::thread{[this, options, nonce,completed=std::move(completed)]()mutable{
            completed(RunGoogleBrowser(options, nonce, cancel_google));
          }};
        });
    });
  }
  void CompleteGoogle(std::string nonce,bool link_account,std::uint64_t generation,GoogleBrowserResult returned){
            auto result = std::make_shared<GoogleBrowserResult>(std::move(returned));
            auto erase = [result] { std::fill(result->proof.begin(), result->proof.end(), '\0'); };
            Enqueue([this, result, nonce, link_account, generation, erase](ae::Domain&) {
              if(generation!=google_generation){erase();return;}
              if (!accounts || result->proof.empty()||result->proof.size()>16384) {
                google_pending = account_busy = false;
                account_status = result->error.empty() ? "Google connection changed; try again" : result->error;
                erase(); dirty = true; return;
              }
              accounts->GoogleFinish(link_account, account_token, nonce, std::move(result->proof),
                  [this, link_account, generation](AccountResult reply) {
                    if (generation != google_generation) return;
                    if (!reply.ok) {
                      google_pending = account_busy = false; account_status = reply.error; dirty = true; return;
                    }
                    auto token = std::move(reply.value);
                    accounts->Identity(token, [this, link_account, generation, token](AccountResult identity) {
                      if (generation != google_generation) return;
                      google_pending = account_busy = false;
                      if (!identity.ok || ((link_account || document.is_valid()) && !account_email.empty() &&
                                           account_email != identity.value)) {
                        account_status = "Google identity does not match this replica's account";
                        dirty = true; return;
                      }
                      account_token = token; account_email = std::move(identity.value);
                      signed_in = account_validated = true; local_editing_allowed = false;
                      account_status = link_account ? "Google account linked" : "Signed in";
                      if (!Persist()) Error("Could not store Google account session");
                      BindAuthorizedLink(); dirty = true;
                    });
                  });
              erase();
            }, erase);
  }
  void CreateInvite(std::string allowed_email) {
    if (!accounts || !signed_in || !document.is_valid() || document->host_uid != Uid()) {
      Status("Sign in as the document owner to invite an account"); return;
    }
    if (account_busy) return;
    public_invite.clear();
    auto const first = allowed_email.find_first_not_of(" \t\r\n");
    auto const last = allowed_email.find_last_not_of(" \t\r\n");
    allowed_email = first == std::string::npos ? std::string{} : allowed_email.substr(first, last - first + 1);
    auto const at = allowed_email.find('@');
    if (allowed_email.size() > 254 || at == std::string::npos || at == 0 ||
        at + 1 == allowed_email.size() || at != allowed_email.rfind('@') ||
        !std::all_of(allowed_email.begin(), allowed_email.end(),
            [](unsigned char c) { return c > 32 && c < 127; })) {
      account_status = "Enter the invitee's editor account email"; dirty = true; return;
    }
    account_status = "Creating invitation...";
    account_busy = true; dirty = true;
    accounts->Invite(account_token, document.id(), std::move(allowed_email),
        [this](AccountResult result) {
          account_busy = false;
          if (result.ok) {
            public_invite = Uid() + "#" + result.value;
            account_status = "Invitation ready. Copy it for the invitee.";
          }
          else account_status = result.error;
          dirty = true;
        });
  }

  // The authenticated transport endpoint owns its edits and undo operations.
  // Snapshot/admission authority remains the explicitly selected room host.
  bool Accept(std::string const& source,
               std::vector<std::uint8_t> const& bytes) {
    SharedSyncMessage message;
    if (!DeserializeSharedSyncMessage(bytes, message)) return false;
    if (message.kind != SharedSyncKind::Event) return true;
    if (!Member(source)) return false;
    if (!ValidateSharedGraphSnapshot(message.graph, Event::kClassId)) return false;
    ae::RamDomainStorage temporary;
    temporary.state = message.graph.layers;
    ae::Domain temporary_domain{temporary};
    ae::DomainGraph graph{&temporary_domain,
                          ae::GraphSerializationScope::NetworkShared};
    auto held = graph.LoadRoot(message.graph.root_id);
    if (!held) return false;
    if (held->GetClassId() == ReplaceEvent::kClassId)
      return held.as<ReplaceEvent>()->author_uid == source;
    if (held->GetClassId() == SetEditEnabledEvent::kClassId)
      return held.as<SetEditEnabledEvent>()->author_uid == source;
    return held->GetClassId() == AdmitEditorPeerEvent::kClassId &&
           source == document->host_uid;
  }

  SharedLinkDescriptor::ptr Descriptor(std::string uid) {
    auto descriptor = SharedLinkDescriptor::ptr::Create(ae::CreateWith{*domain});
    descriptor->endpoint_uid = std::move(uid);
    InitializeRuntimeNode(*descriptor);
    return descriptor;
  }
  void Create() {
    if (failed || !sync || document.is_valid() || !joining_host.empty()) return;
    if (!accounts || !signed_in) { Status("Sign in to create a document"); return; }
    if (creating) return;
    creating = account_busy = true;
    auto pending = CreateDocument(*domain, {Descriptor(Uid())}, Uid(), name);
    accounts->OwnDocument(account_token, pending.id(),
        [this, pending](AccountResult result) {
          creating = account_busy = false;
          if (!result.ok) { account_status = result.error; dirty = true; return; }
          document = pending; Observe(); sync->RegisterNode(document);
          if (!Persist()) { Error("Could not commit the document"); return; }
          Status("Document created. Create an account invitation");
        });
  }
  void Join(std::string host) {
    if (failed || !sync || document.is_valid() || host.empty() || host == Uid())
      return;
    if (!accounts || !signed_in) { Status("Sign in to join a document"); return; }
    auto const separator = host.find('#');
    if (separator == std::string::npos || separator + 1 == host.size()) {
      Status("Enter an account invitation"); return;
    }
    invitation = host.substr(separator + 1);
    host.resize(separator);
    if (host.empty() || host == Uid() || !native->WatchPeer(host)) {
      Status("Invalid host ID"); return;
    }
    joining_host = std::move(host);
    next_join = 0;
    if (!Persist()) { Error("Could not save the host selection"); return; }
    Status("Finding the host document...");
  }
  void Attach(SharedNode::ptr imported) {
    auto held = domain->Find(imported.id());
    document = Document::ptr{domain.get(), imported.id(), {}, held};
    Observe();
    expected = {};
    joining_host.clear();
    invitation.clear(); admission_grant.clear();
    Status("Connected");
  }
  void Incoming(std::string const& source, Frame const& frame) {
    if (failed || !sync) return;
    if (frame.kind == Kind::Discover) {
      if (document.is_valid() && document->host_uid == Uid())
        offers[source] = document.id();
    } else if (frame.kind == Kind::Offer) {
      if (source != joining_host || document.is_valid() || expected.is_valid() ||
          !frame.document.is_valid()) return;
      expected = frame.document;
      if (!Persist()) { Error("Could not save the document selection"); return; }
      sync->ExpectInitialState(expected, source, Document::kClassId,
          [this](SharedNode::ptr imported) { Attach(std::move(imported)); });
      next_join = 0;
    } else if (frame.kind == Kind::Join) {
      if (!document.is_valid() || document->host_uid != Uid() ||
          frame.document != document.id() || !frame.request.is_valid() ||
          frame.name.empty() || frame.authorization.empty() ||
          admitted_requests[source].contains(frame.request) ||
          pending_admissions.contains(source) || !accounts || !signed_in)
        return;
      if (!native->WatchPeer(source)) return;
      pending_admissions.insert(source);
      accounts->Admit(account_token, document.id(), source, frame.authorization,
          [this, source, frame](AccountResult result) {
            pending_admissions.erase(source);
            if (!result.ok) {
              if (result.retryable) {
                Status("Account service unavailable. Retrying participant authorization.");
                return;
              }
              Frame denied; denied.kind = Kind::Denied; denied.document = document.id();
              (void)link->SendFrame(source, denied);
              Status("Participant account authorization rejected"); return;
            }
            bool accepted;
            if (Member(source)) accepted = sync->QueueInitialState(document.id(), source, true);
            else {
              auto event = InstantiateEvent(prefabs->admit_peer);
              if (!event) return;
              event->link = Descriptor(source); event->name = frame.name;
              accepted = sync->AdmitPeer(document.id(), event, source);
            }
            if (accepted) admitted_requests[source].insert(frame.request);
            else Error("Could not admit the participant");
            if(accepted)EDITOR_TELE_INFO(EditorPeerAdmitted,"Peer admission accepted");
          });
    } else if (frame.kind == Kind::Denied) {
      if (source == joining_host) {
        admission_grant.clear(); Status("The account invitation was rejected");
      }
    } else if (frame.kind == Kind::Caret) {
      if (!document.is_valid() || frame.document != document.id() ||
          !Member(source) || source == Uid() || !frame.request.is_valid() ||
          frame.sequence == 0) return;
      auto found = carets.find(source);
      if (found != carets.end() && found->second.incarnation == frame.request &&
          frame.sequence <= found->second.sequence) return;
      carets[source] = {frame.start, frame.end, frame.request,
                         frame.sequence, now};
      dirty = true;
    }
  }

  void Edit(std::uint64_t observed_revision, std::string const& text, std::uint64_t sequence) {
    TraceEditorInput("editor-edit", observed_revision, sequence, !failed && document.is_valid());
    edit_sequence = std::max(edit_sequence, sequence);
    dirty = true;
    if (failed || !document.is_valid()) return;
    if (!signed_in && !local_editing_allowed) { Status("Sign in to edit this document"); return; }
    auto found = observations.find(observed_revision);
    if (found == observations.end()) {
      TraceEditorInput("editor-observation", observed_revision, sequence, false);
      Status("Edit observation expired");
      return;
    }
    std::vector<std::uint32_t> next;
    if (!DecodeTextUtf8(text, next)) { Status("Invalid Unicode text"); return; }
    auto& prior = found->second;
    std::size_t prefix = 0;
    while (prefix < prior.scalars.size() && prefix < next.size() &&
           prior.scalars[prefix] == next[prefix]) ++prefix;
    auto old_end = prior.scalars.size(), new_end = next.size();
    while (old_end > prefix && new_end > prefix &&
           prior.scalars[old_end - 1] == next[new_end - 1]) {
      --old_end; --new_end;
    }
    if (old_end == prefix && new_end == prefix) return;
    if (document->max_lamport == std::numeric_limits<std::uint64_t>::max()) {
      Error("Document logical clock exhausted"); return;
    }
    auto event = InstantiateEvent(prefabs->replace);
    if (!event) return;
    event->anchor = prefix == 0 ? AtomId{} : prior.ids[prefix - 1];
    event->erased.assign(prior.ids.begin() + prefix, prior.ids.begin() + old_end);
    event->inserted.assign(next.begin() + prefix, next.begin() + new_end);
    event->lamport = document->max_lamport + 1;
    event->author_uid = Uid();
    auto const id = event.id();
    undo.push_back(id);
    redo.clear();
    TraceEditorInput("editor-commit-start", observed_revision, sequence);
    bool const committed = sync->CommitLocal(document.id(), event);
    TraceEditorInput("editor-commit-complete", observed_revision, sequence, committed);
    if (!committed) {
      Error("Could not commit the edit"); return;
    }
    QueuePushPeers();
    EDITOR_TELE_INFO(EditorReplaceCommitted,"Replace committed inserted={} erased={}",event->inserted.size(),event->erased.size());
    // Subsequent native input may retain the same observed UI revision.
    // Advance only that input's basis, preserving remote-only IDs in Document.
    prior.ids.erase(prior.ids.begin() + prefix, prior.ids.begin() + old_end);
    std::vector<AtomId> inserted;
    for (std::size_t i = 0; i < event->inserted.size(); ++i)
      inserted.push_back({id, static_cast<std::uint32_t>(i)});
    prior.ids.insert(prior.ids.begin() + prefix, inserted.begin(), inserted.end());
    prior.scalars = std::move(next);
    auto const position = new_end;
    local_start = local_end = {position == 0 ? AtomId{} : prior.ids[position - 1]};
    caret_set = true;
    ++caret_sequence;
    dirty = true;
  }
  void Move(std::uint64_t observed_revision, std::uint64_t start,
            std::uint64_t end) {
    auto found = observations.find(observed_revision);
    if (!document.is_valid() || found == observations.end() ||
        start > found->second.ids.size() || end > found->second.ids.size()) return;
    auto anchor = [&](std::uint64_t position) {
      return CaretAnchor{position == 0 ? AtomId{} : found->second.ids[position - 1]};
    };
    auto const next_start = anchor(start), next_end = anchor(end);
    if (caret_set && local_start == next_start && local_end == next_end) return;
    local_start = next_start;
    local_end = next_end;
    caret_set = true;
    ++caret_sequence;
    dirty = true;
  }
  void Toggle(bool enabled) {
    if (!document.is_valid() || failed || (!signed_in && !local_editing_allowed)) return;
    auto& source = enabled ? redo : undo;
    auto& destination = enabled ? undo : redo;
    if (source.empty()) return;
    auto event = InstantiateEvent(prefabs->set_edit_enabled);
    if (!event) return;
    auto const edit = source.back();
    if (!document->PrepareSetEditEnabled(*event, edit, Uid(), enabled)) return;
    source.pop_back();
    destination.push_back(edit);
    if (!sync->CommitLocal(document.id(), event)) {
      Error("Could not commit undo/redo"); return;
    }
    QueuePushPeers();
    EDITOR_TELE_INFO(EditorToggleCommitted,"Edit toggle committed enabled={}",enabled);
    dirty = true;
  }

  void Publish() {
    dirty = false;
    EditorView next;
    next.local_uid = Uid();
    next.status = status;
    next.ready = sync && !failed && !finished;
    next.in_room = document.is_valid();
    next.can_undo = next.ready && !undo.empty();
    next.can_redo = next.ready && !redo.empty();
    next.edit_sequence = edit_sequence;
    next.account_email = account_email; next.account_status = account_status;
    next.signed_in = signed_in; next.account_busy = account_busy || offline_audit;
    next.can_invite = signed_in && document.is_valid() && document->host_uid == next.local_uid;
    next.invite = public_invite;
    if (mailbox) {
      auto const stats = mailbox->Stats();
      next.mailbox_stored = stats.stored;
      next.mailbox_delivered = stats.delivered;
    }
    Observation observation;
    if (document.is_valid()) {
      next.text = document->TextUtf8();
      observation.ids = document->VisibleIds();
      bool const decoded = DecodeTextUtf8(next.text, observation.scalars);
      if (!decoded) { Error("Invalid materialized Unicode"); return; }
      for (auto const& member : document->members) {
        CaretAnchor start, end;
        if (member.uid == Uid()) {
          start = local_start; end = local_end;
        } else {
          auto found = carets.find(member.uid);
          if (found == carets.end()) continue;
          start = found->second.start; end = found->second.end;
        }
        auto const first = document->ResolveCaret(start);
        auto const last = document->ResolveCaret(end);
        if (first && last)
          next.carets.push_back({member.uid, member.name, *first, *last});
      }
    }
    {
      std::lock_guard lock{view_mutex};
      next.revision = view.revision;
      if (next == view) return;
      next.revision = ++revision;
      observations[revision] = std::move(observation);
      // Keep recent value observations for queued native edits. All entries
      // own scalar IDs, never model pointers or historical graph snapshots.
      while (observations.size() > 256) observations.erase(observations.begin());
      if (next.edit_sequence != 0)
        TraceEditorInput("editor-publish", next.revision, next.edit_sequence, next.can_undo);
      view = std::move(next);
    }
    if (changed) changed();
  }

  void ServiceRouting() {
    std::erase_if(offers, [this](auto const& offer) {
      Frame frame; frame.kind = Kind::Offer; frame.document = offer.second;
      return link->SendFrame(offer.first, frame);
    });
    if (!joining_host.empty() && !document.is_valid() && now >= next_join) {
      Frame frame;
      if (expected.is_valid() && admission_grant.empty()) {
        if (!claiming && accounts && signed_in) {
          claiming = true;
          accounts->Claim(account_token, expected, joining_host, invitation,
              [this](AccountResult result) {
                claiming = false;
                if (result.ok) { admission_grant = std::move(result.value); next_join = 0; }
                else if (result.retryable)
                  Status("Account service unavailable. Retrying the invitation.");
                else Status("The account invitation was rejected");
              });
        }
        next_join = now + 1000000;
        return;
      }
      frame.kind = expected.is_valid() ? Kind::Join : Kind::Discover;
      frame.document = expected;
      frame.name = expected.is_valid() ? name : std::string{};
      frame.request = join_request;
      frame.authorization = admission_grant;
      link->SendFrame(joining_host, frame);
      next_join = now + 1000000;
    }
    if (mailbox) {
      std::vector<std::string> members;
      if (document.is_valid())
        for (auto const& member : document->members) members.push_back(member.uid);
      mailbox->SetScope(document.is_valid() ? document.id() : expected,
          document.is_valid() ? document->host_uid : joining_host, std::move(members));
      mailbox->Service(now);
    }
    if (!document.is_valid()) return;
    if (now >= next_caret) {
      ++caret_sequence;
      next_caret = now + 1000000;
    }
    for (auto const& member : document->members) {
      if (member.uid == Uid()) continue;
      native->WatchPeer(member.uid);
      if (sent_caret[member.uid] == caret_sequence) continue;
      Frame frame;
      frame.kind = Kind::Caret; frame.document = document.id();
      frame.request = incarnation; frame.sequence = caret_sequence;
      frame.start = local_start; frame.end = local_end;
      if (link->SendFrame(member.uid, frame)) sent_caret[member.uid] = caret_sequence;
    }
    if (std::erase_if(carets, [this](auto const& item) {
          return now >= item.second.seen && now - item.second.seen > 5000000;
        })) dirty = true;
  }

  void UpdatePush(std::string provider,std::string address,bool remove) {
    if(!push_local||push_uid.empty())return;
    if(remove){provider=push_local->Provider();address.clear();}
    if(provider!="fcm"&&provider!="apns"&&provider!="web")return;
    if(!remove&&(address.empty()||address.size()>2048))return;
    ++push_generation;push_busy=false;next_push=0;
    if(!push_local->Set(push_uid,std::move(provider),std::move(address),remove))
      Error("Could not persist private push registration");
  }
  void QueuePushPeers() {
    if(push_uid.empty()||!document.is_valid())return;
    for(auto const& member:document->members)if(member.uid!=Uid())push_targets.insert(member.uid);
  }
  void ServicePush() {
    if(push)push->Service(now);
    if(!push||!accounts||!push_local||!signed_in||!account_validated||push_busy||
        now<next_push)return;
    if(!push_local->Pending()){
      if(push_targets.empty())return;
      auto target=*push_targets.begin();push_targets.erase(push_targets.begin());
      if(!document.is_valid()||!Member(target))return;
      push_busy=true;auto generation=push_generation;auto document_id=document.id();
      next_push=now+30000000;
      accounts->WakeGrant(account_token,document_id,target,push_uid,[this,generation,target,document_id](AccountResult grant){
        if(generation!=push_generation)return;
        if(!grant.ok){push_busy=false;push_targets.insert(target);return;}
        push->Authorize(std::move(grant.value),[this,generation,target,document_id](PushResult authorized){
          if(generation!=push_generation)return;
          if(!authorized.ok){push_busy=false;push_targets.insert(target);return;}
          push->Wake(document_id,target,[this,generation,target](PushResult result){
            if(generation!=push_generation)return;push_busy=false;
            if(result.ok){next_push=0;EDITOR_TELE_INFO(EditorPushAccepted,"Document wake accepted");}else push_targets.insert(target);
          });
        });
      });return;
    }
    push_busy=true;auto generation=push_generation;
    next_push=now+30000000;
    accounts->ProviderGrant(account_token,"push-device",push_uid,[this,generation](AccountResult grant){
      if(generation!=push_generation)return;
      if(!grant.ok){push_busy=false;return;}
      push->Authorize(std::move(grant.value),[this,generation](PushResult authorized){
        if(generation!=push_generation)return;
        if(!authorized.ok){push_busy=false;return;}
        auto accepted=[this,generation](PushResult registered){
          if(generation!=push_generation)return;push_busy=false;
          if(registered.ok){
            if(!push_local->Confirm())Error("Could not persist push registration receipt");
            next_push=0;
          }
        };
        if(push_local->Removing())push->Remove(push_local->Provider(),accepted);
        else push->Register(push_local->Provider(),push_local->Address(),accepted);
      });
    });
  }
  void CancelDebugUploads() {
    auto pending=std::move(debug_uploads);debug_uploads.clear();
    for(auto& [id,upload]:pending)if(upload.done)upload.done(false);
  }
  void ServiceDebugUploads() {
    if(!accounts||!signed_in||!account_validated)return;
    for(auto& [id,upload]:debug_uploads) {
      if(upload.sending||now<upload.next)continue;
      upload.sending=true;auto generation=debug_generation;upload.generation=generation;
      accounts->UploadDiagnostic(account_token,upload.record,[this,id,generation](AccountResult receipt){
        auto found=debug_uploads.find(id);
        if(found==debug_uploads.end()||generation!=debug_generation||found->second.generation!=generation)return;
        if(receipt.ok&&receipt.value==id){
          EDITOR_TELE_INFO(EditorDebugAccepted,"Diagnostic immutable receipt accepted");
          auto done=std::move(found->second.done);debug_uploads.erase(found);if(done)done(true);
        }else{
          auto& retry=found->second;retry.sending=false;retry.next=now+retry.delay;
          retry.delay=std::min<std::uint64_t>(retry.delay*2,30000000);
        }
      });
      // A test authority may reply synchronously and erase this entry. Start
      // only one attempt per worker iteration; never retain the erased iterator.
      return;
    }
  }
  void SetTelemetry(EditorTelemetryBuild build) {
    bool platform=build.platform=="windows"||build.platform=="linux"||build.platform=="android"||build.platform=="web"||build.platform=="macos"||build.platform=="ios";
    bool commit=(build.commit.size()==40||build.commit.size()==64)&&build.commit.find_first_not_of("0123456789abcdef")==std::string::npos;
    bool release=!build.release.empty()&&build.release.size()<=64&&build.release.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")==std::string::npos;
    bool epoch=build.build_id.size()==64&&build.build_id.find_first_not_of("0123456789abcdef")==std::string::npos;
    if(!platform||!commit||!release||build.product.empty()||build.product.size()>256||!epoch){
      telemetry_build={};telemetry_enrolled=enrollment_busy=false;next_enrollment=0;++telemetry_generation;return;
    }
    if(telemetry_build==build)return;
    telemetry_build=std::move(build);telemetry_enrolled=enrollment_busy=false;next_enrollment=0;++telemetry_generation;
  }
  void ServiceEnrollment() {
    if(!accounts||!signed_in||!account_validated||telemetry_build.product.empty()||telemetry_enrolled||enrollment_busy||now<next_enrollment)return;
    enrollment_busy=true;auto generation=telemetry_generation;next_enrollment=now+30000000;
    auto const& build=telemetry_build;
    accounts->EnrollTelemetry(account_token,build.platform,build.release,build.product,build.commit,build.build_id,[this,generation](AccountResult receipt){
      if(generation!=telemetry_generation)return;
      enrollment_busy=false;telemetry_enrolled=receipt.ok;
      if(receipt.ok)EDITOR_TELE_INFO(EditorBuildEnrolled,"Native build enrollment accepted");
    });
  }

  void DrainCommands() {
    std::deque<Command> pending;
    { std::lock_guard lock{commands_mutex}; pending.swap(commands); }
    for (auto& command : pending) {
      if (failed) { if (command.reject) command.reject(); }
      else if (auto* input = std::get_if<NativeInput>(&command.work)) {
        if (input->text) Edit(input->revision, *input->text, input->sequence);
        if (!failed && input->caret) Move(input->revision, input->caret->first, input->caret->second);
      } else std::get<ModelObjectProxy::ModelWork>(command.work)(*domain);
    }
  }
  void DrainLocalCommands() {
    std::deque<std::function<void()>> pending;
    {std::lock_guard lock{commands_mutex};pending.swap(local_commands);}
    if(!failed)for(auto& work:pending)work();
  }
  void EnqueueLocal(std::function<void()> work) {
    std::lock_guard lock{commands_mutex};
    if(accepting&&!stopping.load())local_commands.push_back(std::move(work));
  }
  void Enqueue(ModelObjectProxy::ModelWork work, std::function<void()> reject = {}) {
    {
      std::lock_guard lock{commands_mutex};
      if (accepting && !stopping.load()) {
        commands.push_back({std::move(work), std::move(reject)});
        return;
      }
    }
    if (reject) reject();
  }
  void EnqueueNativeInput(NativeInput input) {
    std::lock_guard lock{commands_mutex};
    if (!accepting || stopping.load()) return;
    auto* tail = commands.empty() ? nullptr : std::get_if<NativeInput>(&commands.back().work);
    // Each native edit carries the full field value. The latest value for
    // this observation supersedes its pending prefixes. A new observation or
    // an ordered command (Undo, checkpoint, etc.) starts a separate batch.
    if (!tail || tail->revision != input.revision ||
        (input.text && tail->text && !input.text->starts_with(*tail->text))) {
      commands.push_back({std::move(input), {}});
      return;
    }
    if (input.text) {
      tail->text = std::move(input.text);
      tail->sequence = input.sequence;
      tail->caret.reset();
    }
    if (input.caret) tail->caret = input.caret;
  }
  void RejectCommands() {
    std::deque<Command> pending;
    {
      std::lock_guard lock{commands_mutex};
      accepting = false; pending.swap(commands);
      local_commands.clear();
    }
    for (auto& command : pending) if (command.reject) command.reject();
  }
  bool InitializeSync() {
    deferred = std::make_unique<DeferredLink>();
    sync = std::make_unique<SharedSyncRuntime>(*domain, *model_storage, *deferred,
        Uid(), [this] { return Persist(); });
    if (!sync->BindEventPrefab(prefabs->replace, backing) ||
        !sync->BindEventPrefab(prefabs->set_edit_enabled, backing) ||
        !sync->BindEventPrefab(prefabs->admit_peer, backing)) {
      sync.reset();
      Error("Could not bind the editor's shared event prefabs");
      return false;
    }
    if (document.is_valid()) {
      Observe(); sync->RegisterNode(document); Status("Document restored locally");
    } else if (expected.is_valid()) {
      sync->ExpectInitialState(expected, joining_host, Document::kClassId,
          [this](SharedNode::ptr imported) { Attach(std::move(imported)); });
      Status("Waiting for the host document...");
    }
    return true;
  }
  void BindAuthorizedLink() {
    if (!networking_ready || !deferred || !signed_in || !account_validated) return;
    IByteLink& sync_link = mailbox ? static_cast<IByteLink&>(*mailbox) : *link;
    deferred->Bind(&sync_link);
  }
  bool LoadLocal() {
    ae::RamDomainStorage checkpoint;
    if (!LoadUserStorageFile(checkpoint, EditorReplicaCheckpointDirectory(replica_store)))
      return false;
    auto const has_checkpoint = !checkpoint.state.empty();
    SplitReplicaCheckpoint(checkpoint, user_storage, local_storage);
    if (has_checkpoint && !local_storage.state.contains(kSessionId)) return false;
    InstallSessionEventBacking(backing);
    ownership_storage = std::make_unique<ClientLocalDomainStorage>(
        user_storage, local_storage, backing, std::set<ae::ObjId>{kSessionId});
    model_storage = std::make_unique<OverlayDomainStorage>(*ownership_storage, backing,
        CollectStoredObjectIds(backing));
    domain = std::make_unique<ae::Domain>(*model_storage);
    ae::DomainGraph graph{domain.get()};
    auto supply = graph.LoadRoot(kSessionPrefabs);
    if (!supply || supply->GetClassId() != SessionEventPrefabs::kClassId)
      return false;
    prefabs = SessionEventPrefabs::ptr{domain.get(), kSessionPrefabs, {},
                                     std::move(supply)};
    if (has_checkpoint) {
      auto held = graph.LoadRoot(kSessionId);
      if (!held || held->GetClassId() != SessionRoot::kClassId) return false;
      root = SessionRoot::ptr{domain.get(), kSessionId, {}, held};
      local_uid = root->endpoint;
      if (local_uid.empty()) return false;
      document = root->document; joining_host = root->joining_host;
      if (document.is_valid()) {
        auto const restored = document.Load();
        if (!restored) return false;
        for (auto const& record : restored->journal) {
          auto const event = record.event.Load();
          if (!event) return false;
          auto const origin = DocumentEventOrigin(event->GetClassId());
          if (!origin.is_valid() || event->origin_id() != origin) return false;
        }
      }
      expected = root->expected; undo = root->undo; redo = root->redo;
      account_token = root->account_token; account_email = root->account_email;
      invitation = root->invitation;
      root->SetImmediateEventCompaction(true);
      signed_in = !account_token.empty();
      account_status = signed_in ? "Local account session restored" : "Sign in to collaborate";
      if (!InitializeSync()) return false;
    }
    return true;
  }
  bool InitializeIdentity(std::string const& endpoint) {
    if (!local_uid.empty() && local_uid != endpoint) return false;
    local_uid = endpoint;
    if (!root.is_valid()) {
      root = SessionRoot::ptr::Create(ae::CreateWith{*domain}.with_id(kSessionId));
      root->endpoint = Uid();
      root->document = {};
      root->joining_host.clear();
      root->expected = {};
      root->undo.clear();
      root->redo.clear();
      root->account_token.clear();
      root->account_email.clear();
      root->invitation.clear();
      InitializeRuntimeNode(*root);
    }
    root->SetImmediateEventCompaction(true);
    return true;
  }

  bool InitializeOfflineAudit() {
    constexpr char endpoint[] = "84bf5ce1-d457-432b-b010-b1669aee1958";
    if (!InitializeIdentity(endpoint) || signed_in || expected.is_valid() ||
        !joining_host.empty()) return false;
    if (!sync && !InitializeSync()) return false;
    if (!document.is_valid()) {
      document = CreateDocument(*domain, {Descriptor(Uid())}, Uid(), name);
      Observe();
      sync->RegisterNode(document);
    }
    local_editing_allowed = true;
    account_status = "Accounts and collaboration disabled";
    Status("Offline audit - local document");
    return Persist();
  }

  bool InitializeModel() {
    if (!InitializeIdentity(native->EndpointId())) return false;
    if(!push_uid.empty()) {
      push=std::make_unique<EditorPush>(*native,push_uid,"shared-editor");
      // A new connection loses the short-lived service authorization. Reapply
      // the latest device address from LOCAL, without copying it into USER.
      if(!push_local->Provider().empty()&&!push_local->Pending()&&
          !push_local->Set(push_uid,push_local->Provider(),push_local->Address(),false))return false;
    }
    if (accounts_factory) accounts = accounts_factory(*native, accounts_uid);
    else if (!accounts_uid.empty()) accounts = MakeEditorAccounts(*native, accounts_uid);
    signed_in = !account_token.empty();
    if (accounts && signed_in) {
      accounts->Identity(account_token, [this](AccountResult result) {
        account_validated = result.ok;
        if (result.ok) {
          account_email = result.value; account_status = "Signed in"; BindAuthorizedLink();
        } else {
          if (result.error == "Sign in required") signed_in = false;
          local_editing_allowed = document.is_valid();
          if (deferred) deferred->Bind(nullptr);
          account_status = "Account validation unavailable; local replica retained";
        }
        dirty = true;
      });
    }
    link = std::make_unique<EditorLink>(*native,
        [this](auto const& source, Frame const& frame) { Incoming(source, frame); },
        [this](auto const& source, auto const& bytes) { return Accept(source, bytes); },
        [this](auto const& source, auto const& bytes) {
          return mailbox && mailbox->OnBytes(source, bytes);
        });
    if (!mailbox_uid.empty()) {
      if (!native->WatchPeer(mailbox_uid)) return false;
      mailbox = std::make_unique<EditorMailboxClient>(*link, *native, Uid(), mailbox_uid,
          [this](auto const& source, auto const& bytes, IByteLink::Receiver const& receiver) {
            if (!sync || sync->failed() || !Accept(source, bytes)) return false;
            auto const rejected = sync->rejected_messages();
            receiver(source, bytes);
            return !sync->failed() && sync->rejected_messages() == rejected;
          }, [this] { dirty = true; });
    }
    if (!sync && !InitializeSync()) return false;
    networking_ready = true;
    QueuePushPeers();
    BindAuthorizedLink();
    if (!document.is_valid() && !expected.is_valid()) Status("Create a document or join a host");
    if (!Persist()) { Error("Could not persist editor initialization"); return false; }
    return true;
  }
  void DetachNetwork() {
    ++telemetry_generation;enrollment_busy=false;
    ++debug_generation;
    for(auto& [id,upload]:debug_uploads){upload.sending=false;upload.next=std::max(upload.next,now+250000);}
    ++push_generation;push_busy=false;push.reset();next_push=0;
    accounts.reset();
    if (deferred) deferred->Bind(nullptr);
    mailbox.reset(); link.reset(); native = nullptr; connection.reset();
    networking_ready = account_validated = false;
    creating = claiming = account_busy = false;
    pending_admissions.clear(); admission_grant.clear();
    next_join = 0;
  }
  void RetryConnection() {
    DetachNetwork();
    next_connection = now + retry_delay;
    retry_delay = std::min<std::uint64_t>(retry_delay * 2, 8000000);
    Status(document.is_valid() ? "Document ready locally; reconnecting" : "Connection retry scheduled");
    EDITOR_TELE_INFO(EditorReconnectScheduled,"Connection retry scheduled delay_us={}",retry_delay);
  }
  void Run() {
    {std::lock_guard lock{google_callback_gate->mutex};google_callback_gate->owner=this;}
    struct FinishCommands {
      Impl& owner;
      ~FinishCommands() {
        owner.RejectCommands();
        owner.Cleanup();
      }
    } finish{*this};
    failed = finished = false;
    enrollment_busy=telemetry_enrolled=false;next_enrollment=0;++telemetry_generation;
    EDITOR_TELE_INFO(EditorWorkerStarted,"Editor worker started");
    dirty = true;
    status = "Connecting...";
    user_storage = {}; local_storage = {};
    profile_lock.reset(); replica_lock.reset();
    if (replica_store.empty()) replica_store = profile / "replica";
    observations.clear(); undo.clear(); redo.clear(); carets.clear();
    offers.clear(); admitted_requests.clear(); sent_caret.clear();
    pending_admissions.clear(); account_busy = creating = claiming = false;
    google_pending = false; cancel_google.store(false); ++google_generation;
    account_token.clear(); account_email.clear(); signed_in = local_editing_allowed = account_validated = false;
    local_uid.clear(); networking_ready = false;
    next_connection = 0; retry_delay = 250000;
    admission_grant.clear(); invitation.clear(); public_invite.clear();
    joining_host.clear(); expected = {};
    caret_set = false; local_start = {}; local_end = {};
    next_caret = next_join = caret_sequence = edit_sequence = 0;
    incarnation = ae::ObjId::GenerateUnique();
    join_request = ae::ObjId::GenerateUnique();
    EnsureEditorRegistration();
    EnsureClientLocalStateRegistration();
    if (name.size() > 256 || (prepare && !prepare())) {
      Error("Could not prepare the editor profile"); Publish(); return;
    }
    std::error_code error;
    std::filesystem::create_directories(profile, error);
    if (error) { Error("Could not create the editor profile"); Publish(); return; }
    std::filesystem::create_directories(replica_store, error);
    if (error) { Error("Could not create the replica store"); Publish(); return; }
    profile_lock = std::make_unique<update_lab::FileLock>(EditorEndpointLockPath(profile));
    replica_lock = std::make_unique<update_lab::FileLock>(replica_store / "editor-replica.lock");
    if (!profile_lock->acquired() || !replica_lock->acquired()) {
      Error("Editor profile or replica is already open"); Publish();
      profile_lock.reset(); replica_lock.reset(); return;
    }
    auto const earlier_replica = std::filesystem::exists(replica_store / "user.bin", error);
    if (earlier_replica) {
      Error("Unsupported editor replica format");
      Publish();
      return;
    }
    if (error || !LoadLocal()) {
      Error("Could not load the native editor replica");
      Publish();
      return;
    }
    push_local=std::make_unique<EditorPushLocal>(profile/"local"/"push",flush);
    if(!push_local->Open()){Error("Could not load private push LOCAL");Publish();return;}
    if (offline_audit && !InitializeOfflineAudit()) {
      Error("Could not initialize the offline audit document");
      Publish();
      return;
    }
    // Publish the owned local graph before constructing or servicing the SDK.
    // Dormant registration cannot hold the local document behind a network wait.
    if (dirty) Publish();
    while (!stopping.load()) {
      auto const time = ReadConnectionTime();
      now = time.monotonic_us;
      if (!offline_audit && !connection && !failed && now >= next_connection) {
        auto adapters = factory ? factory(EditorEndpointSdkPath(profile)) : ConnectionAdapters{};
        if (adapters.transport && adapters.presence) {
          connection = std::make_unique<ConnectionRuntime>(std::move(adapters));
          native = &connection->Transport();
        } else RetryConnection();
      }
      if (connection) connection->Service(time);
      DrainLocalCommands();
      if (!failed && native && native->Phase() == TransportPhase::Failed) RetryConnection();
      if (native && !networking_ready && !failed && native->Ready()) {
        if (flush && !flush()) Error("Could not store SDK identity");
        if (!failed) {
          if (!InitializeModel()) { if (!failed) RetryConnection(); }
          else retry_delay = 250000;
        }
      }
      if (sync && !failed) {
        if (accounts) accounts->Service(now);
        DrainCommands();
        ServicePush();
        ServiceDebugUploads();
        ServiceEnrollment();
        if (networking_ready) ServiceRouting();
        sync->Service(now);
        if (sync->failed()) Error("Shared document synchronization failed");
      }
      if (dirty) Publish();
      std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    if (push_local && !failed) DrainLocalCommands();
    if (sync && !failed) DrainCommands();
    finished = true;
    EDITOR_TELE_INFO(EditorWorkerStopped,"Editor worker stopped");
    Status("Stopped");
    Publish();
    if (flush) (void)flush();
  }
  void Cleanup() {
    {std::lock_guard lock{google_callback_gate->mutex};google_callback_gate->owner=nullptr;}
    if(google_options.cancel_interactive)google_options.cancel_interactive();
    CancelDebugUploads();
    cancel_google.store(true);
    if (google_worker.joinable()) google_worker.join();
    if (document.is_valid()) document->ClearMaterializedChangeNotifier();
    DetachNetwork(); sync.reset(); deferred.reset(); document.Reset(); root.Reset();
    prefabs.Reset();
    domain.reset(); model_storage.reset(); ownership_storage.reset();
    backing = {};
    push_local.reset();
    profile_lock.reset(); replica_lock.reset();
  }
};

EditorSession::EditorSession(std::filesystem::path profile, std::string name,
    Changed changed, PrepareProfile prepare, FlushProfile flush,
    AdaptersFactory adapters)
    : impl_{std::make_unique<Impl>(std::move(profile), std::move(name),
          std::move(changed), std::move(prepare), std::move(flush),
          std::move(adapters))} {}
EditorSession::~EditorSession() { Stop(); }
void EditorSession::EnableOfflineAudit() {
  if (impl_->thread.joinable()) std::abort();
  impl_->offline_audit = true;
}
void EditorSession::EnableNativeInputBatching() {
  if (impl_->thread.joinable()) std::abort();
  impl_->batch_native_input = true;
}
void EditorSession::Start() {
  std::lock_guard lock{impl_->lifecycle_mutex};
  if (impl_->thread.joinable()) return;
  impl_->stopping.store(false);
  { std::lock_guard commands_lock{impl_->commands_mutex}; impl_->accepting = true; }
  impl_->thread = std::thread{[owner = impl_.get()] { owner->Run(); }};
}
void EditorSession::Stop() {
  std::lock_guard lock{impl_->lifecycle_mutex};
  { std::lock_guard commands_lock{impl_->commands_mutex}; impl_->accepting = false; }
  impl_->stopping.store(true);
  if (impl_->thread.joinable()) impl_->thread.join();
  impl_->RejectCommands();
}
void EditorSession::SetReplicaStore(std::filesystem::path directory) {
  std::lock_guard lock{impl_->lifecycle_mutex};
  if (!impl_->thread.joinable()) impl_->replica_store = std::move(directory);
}
void EditorSession::SetFaultRecorder(FaultRecorder recorder){
  std::lock_guard lock{impl_->lifecycle_mutex};
  if(impl_->thread.joinable())std::abort();impl_->fault_recorder=std::move(recorder);
}
void EditorSession::CrashModel(){
  impl_->proxy.EnqueueModelWork([owner=impl_.get()](ae::Domain&){owner->CrashModel();});
}
void EditorSession::ConfigureMailbox(std::string service_uid) {
  std::lock_guard lock{impl_->lifecycle_mutex};
  if (!impl_->thread.joinable()) impl_->mailbox_uid = std::move(service_uid);
}
void EditorSession::ConfigurePush(std::string service_uid) {
  std::lock_guard lock{impl_->lifecycle_mutex};
  if(!impl_->thread.joinable())impl_->push_uid=std::move(service_uid);
}
void EditorSession::SetTelemetryBuild(EditorTelemetryBuild build) {
  std::lock_guard lock{impl_->lifecycle_mutex};
  if(!impl_->thread.joinable())impl_->SetTelemetry(std::move(build));
  else impl_->EnqueueLocal([owner=impl_.get(),build=std::move(build)]()mutable{owner->SetTelemetry(std::move(build));});
}
void EditorSession::UpdatePushToken(std::string provider,std::string address) {
  impl_->EnqueueLocal([owner=impl_.get(),provider=std::move(provider),address=std::move(address)]()mutable{
    owner->UpdatePush(std::move(provider),std::move(address),false);
  });
}
void EditorSession::RemovePushToken() {
  impl_->EnqueueLocal([owner=impl_.get()]{owner->UpdatePush({},{},true);});
}
void EditorSession::SendDebugRecord(EditorDebugRecord record,std::function<void(bool)> completion) {
  auto reject=[completion]{if(completion)completion(false);};
  impl_->Enqueue([owner=impl_.get(),record=std::move(record),completion=std::move(completion)](ae::Domain&)mutable{
    std::vector<std::uint8_t> encoded;
    if(owner->debug_uploads.size()>=4||owner->debug_uploads.contains(record.id)||!EncodeEditorDebugRecord(record,encoded)){
      if(completion)completion(false);return;
    }
    auto id=record.id;owner->debug_uploads.emplace(id,Impl::DebugUpload{std::move(record),std::move(completion)});
  },std::move(reject));
}
void EditorSession::ConfigureAccounts(std::string service_uid) {
  std::lock_guard lock{impl_->lifecycle_mutex};
  if (!impl_->thread.joinable()) impl_->accounts_uid = std::move(service_uid);
}
void EditorSession::SetAccountsFactory(EditorAccountsFactory factory) {
  std::lock_guard lock{impl_->lifecycle_mutex};
  if (!impl_->thread.joinable()) impl_->accounts_factory = std::move(factory);
}
void EditorSession::ConfigureGoogle(GoogleBrowserOptions options) {
  std::lock_guard lock{impl_->lifecycle_mutex};
  if (!impl_->thread.joinable()) impl_->google_options = std::move(options);
}
void EditorSession::LoginWithGoogle(bool link_account) {
  impl_->proxy.EnqueueModelWork([owner = impl_.get(), link_account](ae::Domain&) {
    owner->Google(link_account);
  });
}
void EditorSession::Authenticate(bool create, std::string email, std::string password) {
  impl_->proxy.EnqueueModelWork([owner = impl_.get(), create, email = std::move(email),
      password = std::move(password)](ae::Domain&) mutable {
    owner->Authenticate(create, std::move(email), std::move(password));
  });
}
void EditorSession::SignOut() {
  impl_->proxy.EnqueueModelWork([owner = impl_.get()](ae::Domain&) { owner->SignOut(); });
}
void EditorSession::CreateInvite(std::string email) {
  impl_->proxy.EnqueueModelWork([owner = impl_.get(), email = std::move(email)](ae::Domain&) {
    owner->CreateInvite(email);
  });
}
void EditorSession::ExportUser(std::filesystem::path directory, TransferCompletion completion) {
  auto reject = [completion] { if (completion) completion(false, "Editor session is unavailable"); };
  impl_->Enqueue([owner = impl_.get(), directory = std::move(directory),
      completion = std::move(completion)](ae::Domain&) {
    std::string error;
    bool const exported = owner->document.is_valid() &&
        ExportEditorUser(*owner->document, directory, error);
    if (!exported && error.empty()) error = "Open a document to export USER";
    if (completion) completion(exported, std::move(error));
  }, std::move(reject));
}
void EditorSession::ImportUser(std::filesystem::path directory, TransferCompletion completion) {
  auto reject = [completion] { if (completion) completion(false, "Editor session is unavailable"); };
  impl_->Enqueue([owner = impl_.get(), directory = std::move(directory),
      completion = std::move(completion)](ae::Domain&) {
    std::string error;
    EditorUserTransfer transfer;
    bool imported = false;
    if (!owner->document.is_valid()) error = "Open or admit the document before merging portable USER";
    else if (ReadEditorUser(directory, transfer, error) &&
             MergeEditorUser(*owner->document, *owner->model_storage, transfer, error)) {
      owner->sync->RegisterNode(owner->document);
      imported = owner->Persist();
      if (!imported) { error = "Could not persist imported USER"; owner->Error(error); }
      owner->dirty = true; owner->Publish();
    }
    if (completion) completion(imported, std::move(error));
  }, std::move(reject));
}
void EditorSession::Checkpoint(std::function<void(bool)> completion) {
  auto reject = [completion] { if (completion) completion(false); };
  impl_->Enqueue([owner = impl_.get(), completion = std::move(completion)](ae::Domain&) {
    bool const saved = owner->Persist();
    if (!saved) owner->Error("Could not checkpoint the editor replica");
    if (owner->dirty) owner->Publish();
    if (completion) completion(saved);
  }, std::move(reject));
}
void EditorSession::InspectReplica(std::function<void(Document const*, std::size_t)> completion) {
  auto reject = [completion] { if (completion) completion(nullptr, 0); };
  impl_->Enqueue([owner = impl_.get(), completion = std::move(completion)](ae::Domain&) {
    if (completion) completion(owner->document.is_valid() ? &*owner->document : nullptr,
                              owner->sync ? owner->sync->rejected_messages() : 0);
  }, std::move(reject));
}
void EditorSession::CreateRoom() {
  impl_->proxy.EnqueueModelWork([owner = impl_.get()](ae::Domain&) { owner->Create(); });
}
void EditorSession::JoinRoom(std::string host) {
  impl_->proxy.EnqueueModelWork([owner = impl_.get(), host = std::move(host)](ae::Domain&) {
    owner->Join(host);
  });
}
void EditorSession::EditText(std::uint64_t revision, std::string text,
                             std::uint64_t sequence, bool native_append) {
  if (impl_->batch_native_input && native_append) {
    impl_->EnqueueNativeInput({.revision = revision, .sequence = sequence, .text = std::move(text)});
    return;
  }
  impl_->proxy.EnqueueModelWork([owner = impl_.get(), revision, sequence, text = std::move(text)](ae::Domain&) {
    owner->Edit(revision, text, sequence);
  });
}
void EditorSession::MoveCaret(std::uint64_t revision, std::uint64_t start, std::uint64_t end) {
  if (impl_->batch_native_input) {
    impl_->EnqueueNativeInput({.revision = revision, .caret = std::pair{start, end}});
    return;
  }
  impl_->proxy.EnqueueModelWork([owner = impl_.get(), revision, start, end](ae::Domain&) {
    owner->Move(revision, start, end);
  });
}
void EditorSession::Undo() {
  impl_->proxy.EnqueueModelWork([owner = impl_.get()](ae::Domain&) { owner->Toggle(false); });
}
void EditorSession::Redo() {
  impl_->proxy.EnqueueModelWork([owner = impl_.get()](ae::Domain&) { owner->Toggle(true); });
}
EditorView EditorSession::View() const {
  std::lock_guard lock{impl_->view_mutex}; return impl_->view;
}
}  // namespace apptraverse::example::shared_editor
