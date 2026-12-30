#pragma once
#include "room.h"
#include "counter_supply.h"
#include "apptraverse/embedded_distilled_domain.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/single_file_user_storage.h"

#include <algorithm>

namespace guest_counter {
class RoomRoot final : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("guest_counter::RoomRoot", RoomRoot, ae::Obj, 0)
 protected:
  RoomRoot() = default;
 public:
  explicit RoomRoot(ae::ObjProp prop) : Obj{prop} {}
  Counter::ptr node;
  AE_OBJECT_REFLECT(AE_MMBR(node))
  template<class D> void Load(ae::Version<0>, D& d) { d(node); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(node); }
};
APPTRAVERSE_REGISTER(RoomRoot);
inline constexpr ae::ObjId::Type kRoomRoot = 0x07C10008;

// One transport and one native shared graph per room. The service's own
// transport carries membership commands, never counter changes.
class Room {
 public:
  Room(std::unique_ptr<IConnectionTransport> link, Bytes& checkpoint)
      : checkpoint_(checkpoint), link_(std::move(link)),
        storage_(state_, backing_, EmbeddedSupplyConstantIdSet(supply_)), domain_(storage_) {
    InstallEmbeddedDistilledBacking(backing_, supply_);
    if (checkpoint.empty()) return;
    if (!DeserializeNativeStorage(state_, checkpoint)) std::abort();
    ae::DomainGraph graph{&domain_};
    auto loaded = graph.LoadRoot(ae::ObjId{kRoomRoot});
    if (!loaded || loaded->GetClassId() != RoomRoot::kClassId) std::abort();
    root_ = RoomRoot::ptr{&domain_, loaded->obj_id, {}, loaded};
    node_ = root_->node;
    node_.Load();
    node_->local_state.Load();
  }

  void Tick(ConnectionTime now) {
    link_->Service(now);
    if (!link_->Ready() || link_->EndpointId().empty()) return;
    if (!sync_) Start();
    ServiceRoom(*sync_, *node_, now.monotonic_us, next_);
    if (sync_->failed()) std::abort();
  }

  std::string Address() const {
    if (!sync_) return {};
    return link_->EndpointId() + " " + std::to_string(node_.id().id());
  }

  IConnectionTransport& Transport() { return *link_; }

  void PeerOnline(std::string const& uid) {
    if (sync_) sync_->SetInitialRetryInterval(node_.id(), uid, 5000000);
  }

  bool Admit(std::string const& uid) {
    if (!sync_ || uid == link_->EndpointId()) return false;
    for (auto const& link : node_->links)
      if (link->endpoint_uid == uid) return true;
    auto event = CloneEventPrefab(Prefab<AddSharedLinkEvent>(kJoinPrefab));
    if (!event.is_loaded()) return false;
    event->link = Descriptor(uid);
    return sync_->AdmitPeer(node_.id(), event, uid);
  }

  bool Leave(std::string const& uid, std::uint64_t through) {
    if (!sync_ || uid == link_->EndpointId()) return false;
    if (node_->local_state->ReceivedPrefix(uid).index < through) return false;
    for (auto const& link : node_->links) {
      if (link->endpoint_uid != uid) continue;
      auto event = CloneEventPrefab(Prefab<RemoveSharedLinkEvent>(kLeavePrefab));
      if (!event.is_loaded()) return false;
      event->endpoint_uid = uid;
      return sync_->RemovePeer(node_.id(), event);
    }
    return true;
  }

 private:
  template<class T> ae::ObjPtr<T> Prefab(ae::ObjId::Type id) {
    return ae::ObjPtr<T>::Declare(ae::CreateWith{domain_}.with_id(id));
  }
  SharedLinkDescriptor::ptr Descriptor(std::string const& uid) {
    auto link = SharedLinkDescriptor::ptr::Create(ae::CreateWith{domain_});
    link->endpoint_uid = uid;
    InitializeRuntimeNode(*link);
    return link;
  }
  void Start() {
    auto const& endpoint = link_->EndpointId();
    if (!node_.is_loaded()) {
      root_ = RoomRoot::ptr::Create(ae::CreateWith{domain_}.with_id(kRoomRoot));
      node_ = Counter::ptr::Create(ae::CreateWith{domain_});
      root_->node = node_;
      node_->value = 0;
      node_->links = {Descriptor(endpoint)};
      SharedSyncRuntime::InitializeLocalState(*node_);
      InitializeRuntimeNode(*node_);
    }
    if (node_->links.empty() || node_->links.front()->endpoint_uid != endpoint) std::abort();
    sync_ = std::make_unique<SharedSyncRuntime>(domain_, storage_, *link_, endpoint,
                                                [this] { return Save(); });
    ConfigureRoom(*sync_, endpoint);
    if (!sync_->BindEventPrefab(Prefab<Change>(kChangePrefab), backing_) ||
        !sync_->BindEventPrefab(Prefab<AddSharedLinkEvent>(kJoinPrefab), backing_) ||
        !sync_->BindEventPrefab(Prefab<RemoveSharedLinkEvent>(kLeavePrefab), backing_)) std::abort();
    sync_->RegisterNode(node_);
    if (checkpoint_.empty() && !Save()) std::abort();
  }

  bool Save() {
    ae::DomainGraph graph{&domain_};
    auto& local = node_->local_state;
    return graph.SaveRoot(root_.cached(), root_.id()).IsOk() &&
           graph.SaveRoot(local.as_obj_ptr().cached(), local.id()).IsOk() &&
           SerializeNativeStorage(state_, checkpoint_);
  }
  Bytes& checkpoint_;
  std::unique_ptr<IConnectionTransport> link_;
  EmbeddedDistilledGraph const& supply_ = embedded_distilled::guest_counter::kEmbeddedGraph;
  ae::RamDomainStorage state_, backing_;
  OverlayDomainStorage storage_;
  ae::Domain domain_;
  RoomRoot::ptr root_;
  Counter::ptr node_;
  std::unique_ptr<SharedSyncRuntime> sync_;
  std::uint64_t next_{};
};
}
