#include "editor_push_local.h"
#include "apptraverse/client_local_state.h"
#include "apptraverse/node_for.h"
#include "apptraverse/event_for.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/single_file_user_storage.h"
namespace apptraverse::example::shared_editor {
namespace {
constexpr ae::ObjId kRoot{0x7e000005};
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
  void Change(std::string,std::string,std::string,bool,bool);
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
void DeviceState::Apply(DeviceEvent const& event){service=event.service;provider=event.provider;address=event.address;pending=event.pending;remove=event.remove;NoteMaterializedChange();}
void DeviceState::Change(std::string s,std::string p,std::string a,bool pending,bool remove){
  auto event=DeviceEvent::ptr::Create(ae::CreateWith{*domain});event->service=std::move(s);event->provider=std::move(p);event->address=std::move(a);event->pending=pending;event->remove=remove;CommitLocal(event);
}
APPTRAVERSE_REGISTER(DeviceState);APPTRAVERSE_REGISTER(DeviceEvent);
}
struct EditorPushLocal::Impl{
  std::filesystem::path directory;std::function<bool()> flush;ae::RamDomainStorage storage;
  std::unique_ptr<ae::Domain> domain;DeviceState::ptr root;
  bool Save(){ae::RamDomainStorage saved;SavePersistedObjectGraphToRam(*root,saved);if(!SaveUserStorageFile(saved,directory)||(flush&&!flush()))return false;storage=std::move(saved);return true;}
};
EditorPushLocal::EditorPushLocal(std::filesystem::path directory,std::function<bool()> flush)
  :impl_(std::make_unique<Impl>(Impl{std::move(directory),std::move(flush)})){}
EditorPushLocal::~EditorPushLocal()=default;
bool EditorPushLocal::Open(){
  auto& p=*impl_;EnsureCoreObjectRegistration();EnsureClientLocalStateRegistration();std::error_code error;std::filesystem::create_directories(p.directory,error);if(error||!LoadUserStorageFile(p.storage,p.directory))return false;
  p.domain=std::make_unique<ae::Domain>(p.storage);
  if(p.storage.state.empty()){
    p.root=DeviceState::ptr::Create(ae::CreateWith{*p.domain}.with_id(kRoot));InitializeRuntimeNode(*p.root);
  }else{ae::DomainGraph graph{p.domain.get()};auto held=graph.LoadRoot(kRoot);if(!held||held->GetClassId()!=DeviceState::kClassId)return false;p.root=DeviceState::ptr{p.domain.get(),kRoot,{},held};}
  p.root->SetImmediateEventCompaction(true);return true;
}
bool EditorPushLocal::Set(std::string service,std::string provider,std::string address,bool remove){
  auto& p=*impl_;p.root->Change(std::move(service),std::move(provider),std::move(address),true,remove);return p.Save();
}
bool EditorPushLocal::Confirm(){auto& p=*impl_;p.root->Change(p.root->service,p.root->remove?std::string{}:p.root->provider,p.root->remove?std::string{}:p.root->address,false,false);return p.Save();}
bool EditorPushLocal::Pending()const{return impl_->root->pending;}
bool EditorPushLocal::Removing()const{return impl_->root->remove;}
std::string const& EditorPushLocal::Service()const{return impl_->root->service;}
std::string const& EditorPushLocal::Provider()const{return impl_->root->provider;}
std::string const& EditorPushLocal::Address()const{return impl_->root->address;}
}
