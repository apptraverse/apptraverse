#include "session.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

#include "apptraverse/connection_runtime.h"
#include "apptraverse/distill.h"
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_sync.h"
#include "apptraverse/single_file_user_storage.h"
#include "model.h"
#include "profile_lease.h"
#if defined(BOOK_ORDERS_ENABLE_AETHER)
#include "apptraverse/aether_connection.h"
#endif

namespace book_orders {
namespace {
using namespace apptraverse;
using namespace model;

constexpr ae::ObjId kUserId{0x6200a100}, kLocalId{0x6200a102};
constexpr ae::ObjId kUserUpdate{0x6200a103}, kLocalUpdate{0x6200a104};
constexpr std::string_view kInvitePrefix = "bookorders://join/";

struct Invitation {
  std::string host, target;
  ae::ObjId workspace;

  std::string Code() const {
    return std::string(kInvitePrefix) + host + '/' + IdText(workspace) + '/' + target;
  }
};

Invitation ReadInvite(std::string_view text) {
  auto first = text.find_first_not_of(" \r\n\t");
  if (first == text.npos) return {};
  text = text.substr(first, text.find_last_not_of(" \r\n\t") - first + 1);
  if (!text.starts_with(kInvitePrefix)) return {};
  text.remove_prefix(kInvitePrefix.size());
  auto slash = text.find('/');
  if (slash == text.npos || !IsEndpoint(text.substr(0, slash))) return {};
  auto host = text.substr(0, slash);
  text.remove_prefix(slash + 1);
  slash = text.find('/');
  if (slash == text.npos || !IsEndpoint(text.substr(slash + 1))) return {};
  return {std::string(host), std::string(text.substr(slash + 1)),
          ParseId(std::string(text.substr(0, slash)))};
}

struct UserData {
  std::string endpoint, joining, invite;
  Workspace::ptr own, joined;
  AE_REFLECT_MEMBERS(endpoint, joining, invite, own, joined)
};

struct LocalData {
  // Navigation and editing belong to this installation.
  std::string selected, search, field;
  Filter filter{};
  Sort sort{};
  Theme theme{};
  Language language{};
  int scroll{}, selectionStart{}, selectionEnd{};
  bool editing{};
  StoredOrder draft;
  std::vector<std::string> read;
  AE_REFLECT_MEMBERS(selected, search, field, filter, sort, theme, language,
                     scroll, selectionStart, selectionEnd, editing, draft, read)

  void Set(Preferences value) {
    selected = std::move(value.selected);
    search = std::move(value.search);
    field = std::move(value.field);
    filter = value.filter;
    sort = value.sort;
    theme = value.theme;
    language = value.language;
    scroll = std::max(value.scroll, 0);
    selectionStart = std::max(value.selectionStart, 0);
    selectionEnd = std::max(value.selectionEnd, 0);
    editing = value.editing;
    static_cast<Order&>(draft) = std::move(value.draft);
  }

  Preferences Get() const {
    return {selected, search, field, filter, sort, theme, language, scroll,
            selectionStart, selectionEnd, editing, draft};
  }
};

template <class Profile, class TEvent, class Data>
class ProfileNode : public NodeFor<Profile> {
 public:
  using NodeFor<Profile>::NodeFor;
  void Apply(TEvent const& event) { data = event.data; }
  Data data;
};

#define BOOK_PROFILE(NodeType, EventType, DataType)                                 \
  class EventType;                                                                 \
  class NodeType : public ProfileNode<NodeType, EventType, DataType> {                \
    APPTRAVERSE_NAMED_OBJECT("book_orders::" #NodeType, NodeType, Node, 0)          \
   protected:                                                                      \
    NodeType() = default;                                                          \
   public:                                                                         \
    explicit NodeType(ae::ObjProp prop) : ProfileNode{prop} {}                      \
    AE_OBJECT_REFLECT(AE_MMBR(data))                                                \
    template <class D> void Load(ae::Version<0>, D& d) { d(base_, data); }          \
    template <class D> void Save(ae::Version<0>, D& d) const { d(base_, data); }    \
  };                                                                               \
  class EventType : public EventFor<NodeType, EventType> {                           \
    APPTRAVERSE_NAMED_OBJECT("book_orders::" #EventType, EventType, Event, 0)        \
   protected:                                                                      \
    EventType() = default;                                                         \
   public:                                                                         \
    explicit EventType(ae::ObjProp prop) : EventFor{prop} {}                         \
    AE_OBJECT_REFLECT(AE_MMBR(data))                                                \
    template <class D> void Load(ae::Version<0>, D& d) { d(base_, data); }          \
    template <class D> void Save(ae::Version<0>, D& d) const { d(base_, data); }    \
    DataType data;                                                                 \
  };                                                                               \
  APPTRAVERSE_REGISTER(NodeType);                                                   \
  APPTRAVERSE_REGISTER(EventType)

BOOK_PROFILE(UserProfile, ChangeUser, UserData);
BOOK_PROFILE(LocalProfile, ChangeLocal, LocalData);
#undef BOOK_PROFILE

template <class EventType>
void AuthorProfilePrefab(ae::RamDomainStorage& backing, ae::ObjId id) {
  ae::Domain author{backing};
  auto event = EventType::ptr::Create(ae::CreateWith{author}.with_id(id));
  event->data = {};
  event->SetObjectScope(ae::ObjectScope{id, {}, true});
  SaveDistilledRoot(*event);
}

template <class NodeType, class Data>
typename NodeType::ptr OpenRoot(ae::Domain& domain, ae::RamDomainStorage const& storage,
                                ae::ObjId id, Data initial) {
  if (storage.state.empty()) {
    auto fresh = NodeType::ptr::Create(ae::CreateWith{domain}.with_id(id));
    fresh->data = std::move(initial);
    InitializeRuntimeNode(*fresh);
    fresh->SetImmediateEventCompaction(true);
    return fresh;
  }
  auto existing = NodeType::ptr::Declare(ae::CreateWith{domain}.with_id(id));
  if (!existing.Load()) return {};
  existing->SetImmediateEventCompaction(true);
  return existing;
}

struct PrivateStore {
  ae::RamDomainStorage ram;
  std::unique_ptr<OverlayDomainStorage> overlay;
  std::unique_ptr<ae::Domain> domain;
  std::filesystem::path directory;

  bool Open(std::filesystem::path path, ae::RamDomainStorage& backing, std::set<ae::ObjId> ids) {
    directory = std::move(path);
    if (!LoadUserStorageFile(ram, directory)) return false;
    std::error_code error;
    if (ram.state.empty() && (std::filesystem::exists(directory / "user.bin", error) || error)) return false;
    overlay = std::make_unique<OverlayDomainStorage>(ram, backing, std::move(ids));
    domain = std::make_unique<ae::Domain>(*overlay);
    return true;
  }

  bool Save(ae::Obj& root) {
    ae::RamDomainStorage snapshot;
    SavePersistedObjectGraphToRam(root, snapshot);
    if (!SaveUserStorageFile(snapshot, directory)) return false;
    ram = std::move(snapshot);
    return true;
  }
};

// The established transport remains responsible for authentication and the
// SharedSyncRuntime for replication. Filter ingress using workspace permissions.
class WorkspaceLink final : public IByteLink {
 public:
  using Accept = std::function<bool(std::string const&, std::vector<std::uint8_t> const&)>;
  explicit WorkspaceLink(Accept accept) : accept_(std::move(accept)) {}
  ~WorkspaceLink() override { Bind(nullptr); }

  void Bind(IConnectionTransport* transport) {
    if (transport_ == transport) return;
    if (transport_) transport_->SetReceiver({});
    transport_ = transport;
    if (transport_) transport_->SetReceiver([this](auto const& source, auto const& bytes) {
      if (receiver_ && accept_(source, bytes)) receiver_(source, bytes);
    });
  }
  void SetReceiver(Receiver receiver) override { receiver_ = std::move(receiver); }
  bool Send(std::string const& to, std::vector<std::uint8_t> const& bytes) override {
    return transport_ && transport_->Send(to, bytes);
  }
  LinkAvailability Availability(std::string const& to) const override {
    return transport_ ? transport_->Availability(to) : LinkAvailability::Offline;
  }

 private:
  Accept accept_;
  Receiver receiver_;
  IConnectionTransport* transport_{};
};
}  // namespace

struct Session::Impl {
  Impl(Options config, Changed notify)
      : options(std::move(config)), changed(std::move(notify)),
        proxy([this](auto work) { Post(std::move(work)); }) {
    if (!IsName(options.name)) options.name = "Manager";
    if (options.version != 1) options.version = 2;
    worker = std::thread([this] { Run(); });
  }

  Options options;
  Changed changed;
  mutable std::mutex viewMutex;
  View view;
  std::mutex queueMutex;
  std::condition_variable wait;
  std::deque<ModelObjectProxy::ModelWork> jobs;
  bool stopping{};
  ModelObjectProxy proxy;
  std::thread worker;

  ae::RamDomainStorage backing;
  PrivateStore userStore, localStore;
  UserProfile::ptr user;
  LocalProfile::ptr local;
  std::unique_ptr<shared_text::ProfileLease> lease;
  std::unique_ptr<ConnectionRuntime> connection;
  std::unique_ptr<WorkspaceLink> link;
  std::unique_ptr<SharedSyncRuntime> sync;
  std::string status;
  bool dirty{true}, online{}, failed{};

  void Status(std::string value) {
    if (status == value) return;
    status = std::move(value);
    dirty = true;
  }

  bool Fail(char const* message) {
    failed = true;
    Status(message);
    return false;
  }

  void Post(ModelObjectProxy::ModelWork work) {
    {
      std::lock_guard lock(queueMutex);
      if (stopping) return;
      jobs.push_back(std::move(work));
    }
    wait.notify_one();
  }

  void Stop() {
    {
      std::lock_guard lock(queueMutex);
      stopping = true;
    }
    wait.notify_one();
    if (worker.joinable()) worker.join();
  }

  Workspace& Active() { return *(user->data.joined.is_valid() ? user->data.joined : user->data.own); }

  Role OwnRole(Workspace const& workspace) const {
    if (workspace.owner.empty()) return Role::Manager;
    auto member = workspace.FindMember(user->data.endpoint);
    return member ? member->role : Role::Employee;
  }

  void Observe(Workspace& workspace) {
    workspace.BindMaterializedChangeNotifier(this, +[](void* owner, Node&) {
      static_cast<Impl*>(owner)->dirty = true;
    });
  }

  bool PersistUser() { return !failed && (userStore.Save(*user) || Fail("save-failed")); }

  bool ChangeProfile(UserData data) {
    auto event = FromPrefab<ChangeUser>(*userStore.domain, kUserUpdate);
    if (!event) return Fail("load-failed");
    event->data = std::move(data);
    user->Commit(std::move(event));
    dirty = true;
    return true;
  }

  bool SaveLocal(LocalData data) {
    auto event = FromPrefab<ChangeLocal>(*localStore.domain, kLocalUpdate);
    if (!event) return Fail("load-failed");
    event->data = std::move(data);
    local->Commit(std::move(event));
    dirty = true;
    return localStore.Save(*local) || Fail("save-failed");
  }

  bool Load() {
    if (options.profile.empty()) return false;
    std::error_code error;
    std::filesystem::create_directories(options.profile, error);
    if (error) return false;
    lease = std::make_unique<shared_text::ProfileLease>(options.profile / "profile.lock", error);
    if (error) return Fail("profile-in-use");

    RegisterModel();
    (void)g_apptraverse_registrar_UserProfile;
    (void)g_apptraverse_registrar_ChangeUser;
    (void)g_apptraverse_registrar_LocalProfile;
    (void)g_apptraverse_registrar_ChangeLocal;
    AuthorUpdate(backing);
    AuthorProfilePrefab<ChangeUser>(backing, kUserUpdate);
    AuthorProfilePrefab<ChangeLocal>(backing, kLocalUpdate);
    if (!userStore.Open(options.profile, backing, {kUpdatePrefab, kUserUpdate}) ||
        !localStore.Open(options.profile / "local", backing, {kLocalUpdate})) return false;

    UserData initial;
    if (userStore.ram.state.empty()) initial.own = CreateWorkspace(*userStore.domain);
    user = OpenRoot<UserProfile>(*userStore.domain, userStore.ram, kUserId, std::move(initial));
    LocalData settings{};
    settings.language = options.language;
    local = OpenRoot<LocalProfile>(*localStore.domain, localStore.ram, kLocalId, std::move(settings));
    if (!user || !local || !user->data.own.Load()) return false;
    if (!user->data.endpoint.empty() && !IsEndpoint(user->data.endpoint)) return false;
    if (user->data.joined.is_valid() && !user->data.joined.Load()) return false;
    for (auto workspace : {user->data.own, user->data.joined}) {
      if (!workspace.is_valid()) continue;
      if (workspace->owner.empty()) {
        workspace->SetJournalCompactionBlocked(false);
        workspace->SetImmediateEventCompaction(true);
      } else if (!workspace->local_state.is_valid() || !workspace->FindMember(user->data.endpoint)) {
        return false;
      }
      Observe(*workspace);
    }
    return true;
  }

  bool Accept(std::string const& source, std::vector<std::uint8_t> const& bytes) {
    SharedSyncMessage message;
    if (!DeserializeSharedSyncMessage(bytes, message)) return false;
    if (message.kind != SharedSyncKind::Event) return true;
    auto workspace = sync->FindNode(message.node_id);
    if (!workspace.is_valid() || workspace->GetClassId() != Workspace::kClassId ||
        !static_cast<Workspace const&>(*workspace).FindMember(source) ||
        !sync->ValidateBoundGraph(message.graph)) return false;

    ae::RamDomainStorage scratch;
    scratch.state = message.graph.layers;
    ae::Domain domain{scratch};
    ae::DomainGraph graph{&domain, ae::GraphSerializationScope::NetworkShared};
    auto object = graph.LoadRoot(message.graph.root_id);
    if (!object || object->GetClassId() != OrderEvent::kClassId) return false;
    auto event = object.as<OrderEvent>();
    if (event->who != source || event->kind == Mutation::SetOwner) return false;
    if (event->kind == Mutation::Admit) {
      return source == static_cast<Workspace const&>(*workspace).owner &&
          message.admission.is_valid() && event->link.is_valid() && event->link.Load() &&
          event->link->endpoint_uid == message.admission.joining_endpoint;
    }
    return !message.admission.is_valid() && !event->link.is_valid();
  }

  bool StartSync() {
    if (sync) return true;
    link = std::make_unique<WorkspaceLink>([this](auto const& from, auto const& bytes) {
      return Accept(from, bytes);
    });
    // The cloud route can deliver and persist an event before its reverse
    // write completes. Allow that round trip before queuing a duplicate.
    constexpr auto cloudAckTimeoutUs = 4'000'000ULL;
    constexpr auto defaultAckTimeoutUs = 1'000'000ULL;
    auto const ackTimeoutUs = options.network && !options.adapters
        ? cloudAckTimeoutUs : defaultAckTimeoutUs;
    sync = std::make_unique<SharedSyncRuntime>(*userStore.domain, *userStore.overlay, *link,
        user->data.endpoint, [this] { return PersistUser(); }, ackTimeoutUs);
    auto prefab = OrderEvent::ptr::Declare(ae::CreateWith{*userStore.domain}.with_id(kUpdatePrefab));
    if (!sync->BindEventPrefab(prefab, backing)) return Fail("load-failed");
    for (auto workspace : {user->data.own, user->data.joined}) {
      if (workspace.is_valid() && !workspace->owner.empty()) sync->RegisterNode(workspace);
    }
    ExpectJoin();
    return true;
  }

  void ExpectJoin() {
    if (!sync || user->data.joining.empty()) return;
    auto invitation = ReadInvite(user->data.joining);
    sync->ExpectInitialState(invitation.workspace, invitation.host, Workspace::kClassId,
        [this](SharedNode::ptr imported) {
          auto data = user->data;
          data.joined = Workspace::ptr{userStore.domain.get(), imported.id(), {}, imported.cached()};
          data.joining.clear();
          Observe(*data.joined);
          if (!ChangeProfile(std::move(data))) return;
          auto settings = local->data;
          settings.selected.clear();
          settings.scroll = 0;
          settings.field.clear();
          settings.editing = false;
          settings.draft = {};
          if (SaveLocal(std::move(settings))) Status("joined");
        });
    Status("waiting-for-host");
  }

  void Join(std::string const& code) {
    if (!sync) { Status("identity-required"); return; }
    auto invitation = ReadInvite(code);
    if (!invitation.workspace.is_valid() || invitation.host == user->data.endpoint ||
        invitation.target != user->data.endpoint) { Status("invalid-invite"); return; }
    if (user->data.joined.is_valid()) {
      Status(user->data.joined.id() == invitation.workspace ? "joined" : "workspace-in-use");
      return;
    }
    if (user->data.own->members.size() > 1) { Status("workspace-in-use"); return; }
    if (invitation.Code() == user->data.joining) return;
    if (!user->data.joining.empty()) sync->UnregisterNode(ReadInvite(user->data.joining).workspace);
    auto data = user->data;
    data.joining = invitation.Code();
    if (ChangeProfile(std::move(data)) && PersistUser()) ExpectJoin();
  }

  void Invite(Command const& command) {
    auto& workspace = Active();
    if (!sync) { Status("identity-required"); return; }
    if (workspace.owner != user->data.endpoint) { Status("permission-denied"); return; }
    if (!IsEndpoint(command.endpoint) || command.endpoint == workspace.owner || !IsName(command.name) ||
        (command.role != Role::Employee && command.role != Role::Manager)) {
      Status("invalid-invite");
      return;
    }
    auto code = Invitation{workspace.owner, command.endpoint, workspace.obj_id}.Code();
    if (auto member = workspace.FindMember(command.endpoint)) {
      if (member->role != command.role) { Status("member-already-invited"); return; }
    } else {
      auto event = FromPrefab<OrderEvent>(*userStore.domain, kUpdatePrefab);
      if (!event) { Fail("load-failed"); return; }
      event->kind = Mutation::Admit;
      event->who = user->data.endpoint;
      event->name = command.name;
      event->time = ReadConnectionTime().utc_us / 1000000;
      event->role = command.role;
      event->link = MakeLink(*userStore.domain, command.endpoint);
      if (!sync->AdmitPeer(workspace.obj_id, event, command.endpoint)) {
        if (!failed) Status("invite-failed");
        return;
      }
    }
    auto data = user->data;
    data.invite = std::move(code);
    if (ChangeProfile(std::move(data)) && PersistUser()) Status("invite-ready");
  }

  void CompleteEditing(Action action, std::string const& id) {
    auto settings = local->data;
    if (action == Action::Delete) {
      if (settings.selected != id) return;
      settings.selected.clear();
    } else if (action == Action::Create || action == Action::Edit) {
      settings.selected = id;
    } else {
      return;
    }
    settings.field.clear();
    settings.editing = false;
    settings.draft = {};
    settings.selectionStart = settings.selectionEnd = 0;
    SaveLocal(std::move(settings));
  }

  void Apply(Command const& command) {
    if (!user || failed) return;
    if (command.action == Action::Join) { Join(command.invite); return; }
    if (command.action == Action::Invite) { Invite(command); return; }
    auto& workspace = Active();
    auto role = OwnRole(workspace);
    if (command.action == Action::ReadNotice) {
      if (role != Role::Manager) return;
      auto prefix = IdText(workspace.obj_id) + ':';
      auto notice = std::ranges::find_if(workspace.completions, [&](auto const& item) {
        return command.id == prefix + item.order;
      });
      if (notice == workspace.completions.end()) return;
      auto settings = local->data;
      if (std::ranges::find(settings.read, command.id) != settings.read.end()) return;
      settings.read.push_back(command.id);
      SaveLocal(std::move(settings));
      return;
    }
    if (role != Role::Manager && (command.action == Action::Delete || command.action == Action::LoadDemo)) {
      Status("permission-denied");
      return;
    }
    if (command.action == Action::LoadDemo && workspace.demoLoaded) return;
    auto event = FromPrefab<OrderEvent>(*userStore.domain, kUpdatePrefab);
    if (!event) { Fail("load-failed"); return; }
    event->who = workspace.owner.empty() ? std::string{} : user->data.endpoint;
    event->name = options.name;
    event->time = ReadConnectionTime().utc_us / 1000000;
    bool prepared = PrepareUpdate(workspace, command, options.version, *event);
    if (prepared && command.action == Action::Edit && event->fields == 0) {
      Status({});
      CompleteEditing(command.action, event->data.id);
      return;
    }
    if (!prepared || !workspace.CanApply(*event)) {
      if (command.action == Action::SetCompleted) {
        auto order = workspace.FindOrder(command.id);
        if (order && order->completed == command.completed) return;
      }
      Status("invalid-input");
      return;
    }
    auto id = event->data.id;
    if (workspace.owner.empty()) {
      workspace.Commit(event);
      if (!PersistUser()) return;
    } else if (!sync || !sync->CommitLocal(workspace.obj_id, event)) {
      if (!failed) Status("edit-failed");
      return;
    }
    Status({});
    CompleteEditing(command.action, id);
  }

  bool RegisterEndpoint(std::string const& endpoint) {
    if (!user->data.endpoint.empty()) return user->data.endpoint == endpoint;
    auto& own = *user->data.own;
    auto event = FromPrefab<OrderEvent>(*userStore.domain, kUpdatePrefab);
    if (!event) return Fail("load-failed");
    event->kind = Mutation::SetOwner;
    event->who = endpoint;
    event->name = options.name;
    event->time = ReadConnectionTime().utc_us / 1000000;
    event->link = MakeLink(*userStore.domain, endpoint);
    own.Commit(event);
    if (own.owner != endpoint || !own.journal.empty()) return Fail("edit-failed");
    own.SetImmediateEventCompaction(false);
    own.SetJournalCompactionBlocked(true);
    SharedSyncRuntime::InitializeLocalState(own);
    auto data = user->data;
    data.endpoint = endpoint;
    return ChangeProfile(std::move(data)) && PersistUser();
  }

  void Service(ConnectionTime time) {
    if (failed) return;
    if (connection) {
      connection->Service(time);
      auto& transport = connection->Transport();
      bool connected = transport.Phase() == TransportPhase::Connected;
      if (online != connected) { online = connected; dirty = true; }
      if (transport.Ready() && IsEndpoint(transport.EndpointId())) {
        if (RegisterEndpoint(transport.EndpointId()) && StartSync()) link->Bind(&transport);
        else if (!failed) {
          if (link) link->Bind(nullptr);
          Status("identity-mismatch");
        }
      }
    }
    if (!failed && sync) {
      sync->Service(time.monotonic_us);
      if (sync->failed() && !failed) Fail("sync-failed");
    }
  }

  void Publish() {
    if (!dirty) return;
    View next;
    next.version = options.version;
    next.status = status;
    next.ready = user && local && !failed;
    next.online = online;
    next.preferences.language = options.language;
    if (local) next.preferences = local->data.Get();
    if (user && user->data.own.is_loaded() &&
        (!user->data.joined.is_valid() || user->data.joined.is_loaded())) {
      auto& workspace = Active();
      next.endpoint = user->data.endpoint;
      next.workspace = IdText(workspace.obj_id);
      next.owner = workspace.owner;
      next.invite = user->data.invite;
      next.joined = user->data.joined.is_valid();
      next.role = OwnRole(workspace);
      next.canInvite = !next.owner.empty() && next.owner == next.endpoint;
      next.orders.assign(workspace.orders.begin(), workspace.orders.end());
      next.members.assign(workspace.members.begin(), workspace.members.end());
      next.history.assign(workspace.history.rbegin(), workspace.history.rend());
      if (next.role == Role::Manager && local) {
        auto const& read = local->data.read;
        for (auto item = workspace.completions.rbegin(); item != workspace.completions.rend(); ++item) {
          auto id = next.workspace + ':' + item->order;
          bool reviewed = std::ranges::find(read, id) != read.end();
          next.notices.push_back({std::move(id), item->order, item->customer, item->author, item->time, reviewed});
        }
      }
    }
    {
      std::lock_guard lock(viewMutex);
      view = std::move(next);
    }
    dirty = false;
    if (changed) changed();
  }

  void Run() {
    if (!Load() && !failed) Fail("load-failed");
    if (!failed && !user->data.endpoint.empty()) StartSync();
    Publish();
    if (!failed && options.network) {
      ConnectionAdapters adapters;
      if (options.adapters) adapters = options.adapters(options.profile / "aether");
#if defined(BOOK_ORDERS_ENABLE_AETHER)
      else adapters = MakeAetherConnectionAdapters(
          options.profile / "aether", "book-order-management", {}, true, true, {}, {},
          AetherStreamRouting::CloudRelay);
#endif
      if (adapters.transport && adapters.presence) connection = std::make_unique<ConnectionRuntime>(std::move(adapters));
    }
    for (;;) {
      std::deque<ModelObjectProxy::ModelWork> pending;
      bool end;
      {
        std::unique_lock lock(queueMutex);
        wait.wait_for(lock, std::chrono::milliseconds(20), [&] { return stopping || !jobs.empty(); });
        pending.swap(jobs);
        end = stopping;
      }
      if (userStore.domain) for (auto& job : pending) job(*userStore.domain);
      if (end) break;
      Service(ReadConnectionTime());
      Publish();
    }
    sync.reset();
    link.reset();
    connection.reset();
    local = {};
    user = {};
    lease.reset();
  }
};

Session::Session(Options options, Changed changed)
    : impl_(std::make_unique<Impl>(std::move(options), std::move(changed))) {}

Session::~Session() { Stop(); }

View Session::GetView() const {
  std::lock_guard lock(impl_->viewMutex);
  return impl_->view;
}

void Session::Submit(Command command) {
  impl_->proxy.EnqueueModelWork([impl = impl_.get(), command = std::move(command)](ae::Domain&) {
    impl->Apply(command);
  });
}

void Session::SavePreferences(Preferences settings) {
  impl_->proxy.EnqueueModelWork([impl = impl_.get(), settings = std::move(settings)](ae::Domain&) mutable {
    if (!impl->local || impl->failed) return;
    auto data = impl->local->data;
    data.Set(std::move(settings));
    impl->SaveLocal(std::move(data));
  });
}

void Session::Stop() { impl_->Stop(); }

}  // namespace book_orders
