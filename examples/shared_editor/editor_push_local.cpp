#include "editor_push_local.h"

#include <set>
#include <utility>

#include "apptraverse/client_local_state.h"
#include "apptraverse/node_for.h"
#include "apptraverse/event_for.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/single_file_user_storage.h"

#ifndef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
#include "generated/editor_push_event_supply.h"
#endif

namespace apptraverse::example::shared_editor {
namespace {
constexpr ae::ObjId kRoot{0x7e000005};
// Fixed BACKING IDs below the runtime ID range avoid collisions with saved LOCAL objects.
constexpr ae::ObjId kDeviceEventPrefabs{1};
constexpr ae::ObjId kDeviceChangePrefab{2};
class DeviceEvent;
class DeviceState:public NodeFor<DeviceState,ClientLocalState>{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::PushDeviceLocal",DeviceState,ClientLocalState,0)
 protected:DeviceState()=default;
 public:
  explicit DeviceState(ae::ObjProp prop):NodeFor{prop}{}
  // This private LOCAL graph is excluded from every editor dump/publication.
  // Native reflection remains complete for canonical clone/hydration.
  AE_OBJECT_REFLECT(AE_MMBR(service),AE_MMBR(provider),AE_MMBR(address),AE_MMBR(pending),AE_MMBR(remove))
  template<typename D>void Load(ae::Version<0>,D& d){d(base_,service,provider,address,pending,remove);}
  template<typename D>void Save(ae::Version<0>,D& d)const{d(base_,service,provider,address,pending,remove);}
  std::string service,provider,address;bool pending{},remove{};
  void Apply(DeviceEvent const&);
  bool Change(ae::ObjPtr<DeviceEvent> prefab, std::string service,
              std::string provider, std::string address, bool pending,
              bool remove);
};
class DeviceEvent:public EventFor<DeviceState,DeviceEvent>{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::PushDeviceLocalEvent",DeviceEvent,Event,0)
 protected:DeviceEvent()=default;
 public:
  explicit DeviceEvent(ae::ObjProp prop):EventFor{prop}{}
  AE_OBJECT_REFLECT(AE_MMBR(service),AE_MMBR(provider),AE_MMBR(address),AE_MMBR(pending),AE_MMBR(remove))
  template<typename D>void Load(ae::Version<0>,D& d){d(base_,service,provider,address,pending,remove);}
  template<typename D>void Save(ae::Version<0>,D& d)const{d(base_,service,provider,address,pending,remove);}
  std::string service,provider,address;bool pending{},remove{};
};

class DeviceEventPrefabs final : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::PushDeviceEventPrefabs",
                           DeviceEventPrefabs, ae::Obj, 0)
 protected:
  DeviceEventPrefabs() = default;

 public:
  explicit DeviceEventPrefabs(ae::ObjProp prop) : Obj{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(change))
  template <typename Archive>
  void Load(ae::Version<0>, Archive& archive) { archive(base_, change); }
  template <typename Archive>
  void Save(ae::Version<0>, Archive& archive) const { archive(base_, change); }

  DeviceEvent::ptr change;
};

void DeviceState::Apply(DeviceEvent const& event){service=event.service;provider=event.provider;address=event.address;pending=event.pending;remove=event.remove;NoteMaterializedChange();}
bool DeviceState::Change(ae::ObjPtr<DeviceEvent> prefab, std::string service,
                         std::string provider, std::string address,
                         bool pending, bool remove) {
  auto loaded = prefab.Load();
  if (!loaded) return false;
  auto clone = CloneCanonicalRoot(*domain, *loaded, *domain,
      {.stable_origin = prefab.id(), .stable_prefab_ids = {prefab.id()}});
  if (!clone) return false;
  auto event = DeviceEvent::ptr{std::move(clone.root)};
  event->service = std::move(service);
  event->provider = std::move(provider);
  event->address = std::move(address);
  event->pending = pending;
  event->remove = remove;
  CommitLocal(std::move(event));
  return true;
}

APPTRAVERSE_REGISTER(DeviceState);
APPTRAVERSE_REGISTER(DeviceEvent);
APPTRAVERSE_REGISTER(DeviceEventPrefabs);

#ifdef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
void AuthorDeviceEventPrefabs(ae::RamDomainStorage& backing) {
  backing = {};
  ae::RamDomainStorage scratch;
  ae::Domain author{scratch};
  auto prefabs = DeviceEventPrefabs::ptr::Create(
      ae::CreateWith{author}.with_id(kDeviceEventPrefabs));
  prefabs->change = DeviceEvent::ptr::Create(
      ae::CreateWith{author}.with_id(kDeviceChangePrefab));
  auto& change = *prefabs->change;
  change.service.clear();
  change.provider.clear();
  change.address.clear();
  change.pending = false;
  change.remove = false;
  auto const scope = ae::ObjectScope{kDeviceEventPrefabs, {}, true};
  prefabs->SetObjectScope(scope);
  change.SetObjectScope(scope);
  prefabs->change.SetFlags(prefabs->change.flags() |
                           ae::ObjFlags::kUnloadedByDefault);
  SavePersistedObjectGraphToRam(*prefabs, backing);
}
#endif
}

#ifdef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
ae::ObjId BuildEditorPushEventBacking(ae::RamDomainStorage& backing) {
  AuthorDeviceEventPrefabs(backing);
  return kDeviceEventPrefabs;
}
#endif

struct EditorPushLocal::Impl{
  std::filesystem::path directory;std::function<bool()> flush;ae::RamDomainStorage storage;
  ae::RamDomainStorage backing;
  std::unique_ptr<OverlayDomainStorage> overlay;
  std::unique_ptr<ae::Domain> domain;
  DeviceEventPrefabs::ptr prefabs;
  DeviceState::ptr root;
  bool Save(){ae::RamDomainStorage saved;SavePersistedObjectGraphToRam(*root,saved);if(!SaveUserStorageFile(saved,directory)||(flush&&!flush()))return false;storage=std::move(saved);return true;}
};
EditorPushLocal::EditorPushLocal(std::filesystem::path directory,std::function<bool()> flush)
  :impl_(std::make_unique<Impl>(Impl{std::move(directory),std::move(flush)})){}
EditorPushLocal::~EditorPushLocal()=default;
bool EditorPushLocal::Open() {
  auto& p = *impl_;
  EnsureCoreObjectRegistration();
  EnsureClientLocalStateRegistration();
  std::error_code error;
  std::filesystem::create_directories(p.directory, error);
  ae::RamDomainStorage storage;
  if (error || !LoadUserStorageFile(storage, p.directory)) return false;

  p.root.Reset();
  p.prefabs.Reset();
  p.domain.reset();
  p.overlay.reset();
  p.storage = std::move(storage);
#ifdef APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER
  AuthorDeviceEventPrefabs(p.backing);
#else
  p.backing = {};
  InstallEmbeddedDistilledBacking(
      p.backing, embedded_distilled::shared_editor_push_events::kEmbeddedGraph);
#endif
  p.overlay = std::make_unique<OverlayDomainStorage>(
      p.storage, p.backing,
      std::set<ae::ObjId>{kDeviceEventPrefabs, kDeviceChangePrefab});
  p.domain = std::make_unique<ae::Domain>(*p.overlay);
  ae::DomainGraph graph{p.domain.get()};
  auto supply = graph.LoadRoot(kDeviceEventPrefabs);
  if (!supply || supply->GetClassId() != DeviceEventPrefabs::kClassId) return false;
  p.prefabs = DeviceEventPrefabs::ptr{p.domain.get(), kDeviceEventPrefabs, {},
                                    std::move(supply)};
  if (!p.prefabs->change.is_valid()) return false;

  if (p.storage.state.empty()) {
    p.root = DeviceState::ptr::Create(ae::CreateWith{*p.domain}.with_id(kRoot));
    InitializeRuntimeNode(*p.root);
  } else {
    auto held = graph.LoadRoot(kRoot);
    if (!held || held->GetClassId() != DeviceState::kClassId) return false;
    p.root = DeviceState::ptr{p.domain.get(), kRoot, {}, std::move(held)};
  }
  p.root->SetImmediateEventCompaction(true);
  return true;
}
bool EditorPushLocal::Set(std::string service, std::string provider,
                          std::string address, bool remove) {
  auto& p = *impl_;
  return p.root.is_valid() && p.prefabs.is_valid() &&
         p.root->Change(p.prefabs->change, std::move(service), std::move(provider),
                        std::move(address), true, remove) && p.Save();
}
bool EditorPushLocal::Confirm() {
  auto& p = *impl_;
  return p.root.is_valid() && p.prefabs.is_valid() &&
         p.root->Change(p.prefabs->change, p.root->service,
                        p.root->remove ? std::string{} : p.root->provider,
                        p.root->remove ? std::string{} : p.root->address,
                        false, false) && p.Save();
}
bool EditorPushLocal::Pending()const{return impl_->root->pending;}
bool EditorPushLocal::Removing()const{return impl_->root->remove;}
std::string const& EditorPushLocal::Service()const{return impl_->root->service;}
std::string const& EditorPushLocal::Provider()const{return impl_->root->provider;}
std::string const& EditorPushLocal::Address()const{return impl_->root->address;}
}
