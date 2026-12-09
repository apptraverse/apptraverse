#include "editor_ui_session.h"
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <charconv>
#include <optional>
#include <future>
#include <mutex>
#include "editor_debug_replay.h"
#include "apptraverse/aether_connection.h"
#include "apptraverse/application_model_runtime.h"
#include "apptraverse/application_ui_session.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/single_file_user_storage.h"
#ifndef APPTRAVERSE_EDITOR_UI_PRODUCER
#include "generated/editor_ui_supply.h"
#endif

namespace apptraverse::example::shared_editor::gui {
namespace {
// One process collector, independent of reconnecting SDK identities. This
// context never selects/registers a client. Its native telemetry backend owns
// the same registered AppTraverse/product catalogs as the functional contexts.
class ProcessTelemetryOwner {
 public:
  ProcessTelemetryOwner(std::filesystem::path profile,std::string parent){
    std::promise<bool> initialized;auto ready=initialized.get_future();
    worker_=std::thread{[this,profile=std::move(profile),parent=std::move(parent),
        initialized=std::move(initialized)]()mutable{
      auto connection=OpenAetherConnection(profile,"shared-editor-process-telemetry",{},true,false,
          std::make_shared<std::atomic<bool>>(false),std::move(parent));
      auto transport=MakeAetherTransport(connection);
      bool usable=transport->Phase()!=TransportPhase::Failed;
      initialized.set_value(usable);
      if(!usable)return;
      while(!stopping_.load()){
        transport->Service(ReadConnectionTime());
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
      }
      // Both adapters and the owner SDK are destroyed on their owning thread,
      // only after the caller has joined every functional participant.
    }};
    if(!ready.get())std::abort();
  }
  ~ProcessTelemetryOwner(){stopping_=true;if(worker_.joinable())worker_.join();}
 private:
  std::atomic<bool> stopping_{false};
  std::thread worker_;
};
}
struct Session::Impl {
  Impl(std::filesystem::path profile, std::string name, bool is_host,
       std::string invited, std::function<void()> callback,
       EditorSession::PrepareProfile prepare, EditorSession::FlushProfile flush,
       EditorSession::AdaptersFactory adapters)
      : host{is_host}, invite{std::move(invited)}, display_name{name},
        ui_profile{profile / "ui"},session_profile{profile},flush_profile{flush},changed{std::move(callback)},
        proxy{[this](auto work) { runtime.Post(std::move(work)); }},
        editor{std::move(profile), std::move(name), [this] { Changed(); },
               std::move(prepare), std::move(flush), adapters ? std::move(adapters)
                 : EditorSession::AdaptersFactory{[this](auto const& path) {
                     return MakeAetherConnectionAdapters(path, "shared-node-editor",{},false,true,{},registration_parent);
                   }}} {}
  bool host{}, started{}, initial_action{};
  bool editor_started{},editor_deferred{};
  std::string invite, display_name;
  std::filesystem::path ui_profile,session_profile;
  EditorSession::FlushProfile flush_profile;
  std::string accounts_override,mailbox_override,push_override;
  std::mutex push_input_mutex;
  std::string pending_push_provider,pending_push_address;
  bool pending_push_remove{},push_started{};
  unsigned executable_revision{};
  std::optional<EditorUpdateOptions> update_options;
  std::filesystem::path bitmap_profile;
  std::function<void()> changed;
  std::atomic<bool> stopping{false};
  ApplicationModelRuntime runtime{PublicationObjectSource::CanonicalGraph};
  ModelObjectProxy proxy;
  std::string registration_parent;
  std::unique_ptr<ProcessTelemetryOwner> telemetry_owner;
  EditorSession editor;
  std::unique_ptr<EditorUpdateSession> updates;
  std::thread worker;
  std::unique_ptr<ApplicationUiSession> ui;
  std::function<void(std::vector<std::uint8_t> const&)> capture;
  std::function<void(std::vector<std::uint8_t>&)> fault;
  std::mutex debug_metadata_mutex,debug_io_mutex,debug_pending_mutex;
  std::string debug_locale;
  unsigned debug_release{},debug_executable{};
  std::atomic<std::uint64_t> debug_sequence{};
  bool debug_index_loaded{};
  std::atomic<bool> ui_fault_armed{false};
  std::atomic<bool> debug_uploading{false};
  std::uint64_t next_debug_upload{};
  struct PendingUiPublication{
    std::vector<std::uint8_t> original,ingress;
    bool done{},saved{},faulted{};
  };
  std::unique_ptr<PendingUiPublication> pending_ui;
  std::thread debug_writer;
  std::filesystem::path DebugFile(char const* name)const{return session_profile/"local"/"debug"/name;}
  bool RecordDebug(EditorDebugRecord record){
    {std::lock_guard lock{debug_metadata_mutex};record.locale=debug_locale;record.release=debug_release;record.executable=debug_executable;}
    std::lock_guard lock{debug_io_mutex};
    if(!debug_index_loaded){
      for(unsigned slot=0;slot<4;++slot){EditorDebugRecord old;auto name="ingress-"+std::to_string(slot)+".atd";
        if(ReadEditorDebugRecord(DebugFile(name.c_str()),old))debug_sequence=std::max(debug_sequence.load(),old.sequence);}
      EditorDebugRecord old;if(ReadEditorDebugRecord(DebugFile("last-fault.atd"),old))debug_sequence=std::max(debug_sequence.load(),old.sequence);
      debug_index_loaded=true;
    }
    record.sequence=++debug_sequence;
    bool failed_input=!record.failure.empty();
    auto name=failed_input?std::string{"last-fault.atd"}:"ingress-"+std::to_string(record.sequence%4)+".atd";
    std::vector<std::uint8_t> bounded;
    if(!EncodeEditorDebugRecord(record,bounded)||(!failed_input&&bounded.size()>2*1024*1024))return false;
    auto path=DebugFile(name.c_str());
    return WriteEditorDebugRecord(path,record)&&(!flush_profile||flush_profile());
  }
  void DiagnosticAction(unsigned action){
    if(action==kCrashModel){editor.CrashModel();return;}
    if(action==kCrashUi){ui_fault_armed=true;return;}
    if(action==kReplayFault){
      EditorDebugRecord record;
      if(!ReadEditorDebugRecord(DebugFile("last-fault.atd"),record)||!ReplayEditorDebugRecord(record))
        runtime.TryPost([](ae::Domain& domain){domain.Find(RootId()).as<EditorUi>()->DiagnosticResult("No replayable local fault recording");});
    }
  }
  ae::RamDomainStorage* active_local{};
  ae::RamDomainStorage* active_backing{};
  std::vector<std::uint8_t> adopted_supply;
  std::set<ae::ObjId> local_roots;
  bool SaveLocalRoots(EditorUi& root) {
    ae::DomainGraph graph{root.domain, ae::GraphSerializationScope::LocalPersistent};
    for (auto id : local_roots) {
      auto object = root.domain->Find(id);
      if (!object || !graph.SaveRoot(object, id).IsOk()) return false;
    }
    return true;
  }
  bool Persist(EditorUi& root){return SaveLocalRoots(root)&&SaveUserStorageFile(*active_local,ui_profile/"local");}
  void Changed() {
    auto view = editor.View();
    auto time=ReadConnectionTime().monotonic_us;
    if(view.signed_in&&time>=next_debug_upload&&!debug_uploading.exchange(true)){
      EditorDebugRecord record;std::string accepted;
      if(ReadEditorDebugRecord(DebugFile("last-fault.atd"),record)&&
          (!ReadEditorDebugReceipt(DebugFile("delivered.atr"),accepted)||accepted!=record.id)){
        next_debug_upload=time+30000000;
        auto id=record.id;
        editor.SendDebugRecord(std::move(record),[this,id=std::move(id)](bool delivered){
          if(delivered){std::lock_guard lock{debug_io_mutex};
            delivered=WriteEditorDebugReceipt(DebugFile("delivered.atr"),id)&&(!flush_profile||flush_profile());}
          debug_uploading=false;
          if(delivered)runtime.TryPost([](ae::Domain& domain){domain.Find(RootId()).as<EditorUi>()->DiagnosticResult("Diagnostic delivered and receipted");});
        });
      }else debug_uploading=false;
    }
    if (view.ready && view.signed_in && !initial_action) {
      initial_action = true;
      if (host) editor.CreateRoom();
      else if (!invite.empty()) editor.JoinRoom(invite);
    }
    (void)runtime.TryPost([view = std::move(view)](ae::Domain& domain) mutable {
      domain.Find(RootId()).as<EditorUi>()->Accept(std::move(view));
    });
  }
  void UpdateOnModel(EditorUpdateView value,ae::Domain& domain){
    bool deployed=!value.native_supply.empty();
    {std::lock_guard lock{debug_metadata_mutex};debug_locale=value.locale;debug_release=value.installed_release;debug_executable=value.executable;}
    auto* root=domain.Find(RootId()).as<EditorUi>();
    auto definition=root->release_definition;
    if(!value.native_supply.empty()&&value.native_supply!=adopted_supply){
      if(!AdoptEditorReleaseSupply(*active_backing,domain,value.native_supply,definition)){
        value.ready=false;deployed=false;value.status="Could not adopt the native editor release";
      }else adopted_supply=value.native_supply;
    }
    root->AcceptUpdate(std::move(value),std::move(definition));
    if(!root->update.text.empty()){
      auto caption=ui::SetUiLocalizationSlotUtf8Event::ptr::Create(ae::CreateWith{domain});
      caption->slot_index=0;caption->utf8=root->update.text.at(UpdateTitle)+" - "+display_name;
      if(root->presenter->title->Resolve(0)!=caption->utf8)root->presenter->title->Commit(caption);
    }
    if(editor_deferred&&deployed&&telemetry_owner&&!editor_started)StartEditor(*root);
  }
  void StartEditor(EditorUi& root){
    editor.ConfigureAccounts(accounts_override.empty()?root.deployment->accounts_uid:accounts_override);
    auto mailbox=mailbox_override.empty()?root.deployment->mailbox_uid:mailbox_override;
    if(!mailbox.empty())editor.ConfigureMailbox(std::move(mailbox));
    auto push=push_override.empty()?root.deployment->push_uid:push_override;
    if(!push.empty())editor.ConfigurePush(std::move(push));
    registration_parent=root.deployment->registration_parent_uid;
    editor.Start();editor_started=true;
    std::lock_guard lock{push_input_mutex};push_started=true;
    if(pending_push_remove)editor.RemovePushToken();
    else if(!pending_push_address.empty())editor.UpdatePushToken(std::move(pending_push_provider),std::move(pending_push_address));
    pending_push_remove=false;
  }
  void UpdateChanged(){
    auto value=updates->View();
    (void)runtime.TryPost([this,value=std::move(value)](ae::Domain& domain)mutable{UpdateOnModel(std::move(value),domain);});
  }
  void UpdateAction(unsigned action,std::string argument){
    if(!updates)return;
    switch(action){
      case kDownloadLocale:updates->DownloadLocale(std::move(argument));break;
      case kUseLocale:updates->SelectLocale(std::move(argument));break;
      case kRefreshUpdates:updates->RefreshCatalog();break;
      case kApplyRelease:updates->SelectCandidate();break;
      case kPause:updates->Pause();break;case kResume:updates->Resume();break;
      case kRestartApply:updates->RestartApply();break;
      case kDownloadRelease:{unsigned release{};auto parsed=std::from_chars(argument.data(),argument.data()+argument.size(),release);
        if(parsed.ec==std::errc{}&&parsed.ptr==argument.data()+argument.size())updates->DownloadRelease(release);break;}
    }
  }
  void Run() {
    ae::RamDomainStorage user, local, backing;
#ifdef APPTRAVERSE_EDITOR_UI_PRODUCER
    BuildUiBacking(backing);
#else
    InstallEmbeddedDistilledBacking(backing, embedded_distilled::shared_editor_ui::kEmbeddedGraph);
#endif
    std::set<ae::ObjId> constants;
    for (auto id : CollectStoredObjectIds(backing))
      if (backing.IsConstantObject(id)) constants.insert(id);
    if (!LoadUserStorageFile(local, ui_profile / "local")) std::abort();
    active_local = &local;
    active_backing = &backing;
    local_roots = CollectClientLocalRoots(backing);
    ApplicationModelSessionHooks<EditorUi> hooks;
    hooks.prepare = [this](EditorUi& root) {
      PrepareUiDevice(root);
      root.SetImmediateEventCompaction(true);
      auto title = ui::SetUiLocalizationSlotUtf8Event::ptr::Create(ae::CreateWith{*root.domain});
      title->slot_index = 0;
      title->utf8 = "SharedNode Editor - " + display_name;
      root.presenter->title->Commit(title);
      root.edit = [this](auto revision, std::string text, auto sequence) { editor.EditText(revision, std::move(text), sequence); };
      root.caret = [this](auto revision, auto start, auto end) { editor.MoveCaret(revision, start, end); };
      root.join = [this](std::string host_id) { editor.JoinRoom(std::move(host_id)); };
      root.undo = [this] { editor.Undo(); };
      root.redo = [this] { editor.Redo(); };
      root.authenticate = [this](bool create, std::string email, std::string password) {
        editor.Authenticate(create, std::move(email), std::move(password));
      };
      root.sign_out = [this] { editor.SignOut(); };
      root.invite_user = [this](std::string email) { editor.CreateInvite(std::move(email)); };
      root.update_action=[this](unsigned action,std::string argument){UpdateAction(action,std::move(argument));};
      root.diagnostic_action=[this](unsigned action){DiagnosticAction(action);};
      root.EnableDiagnostics();
      editor.SetFaultRecorder([this](EditorDebugRecord const& record){return RecordDebug(record);});
      // An actionable invite is runtime-only; the UI mirror carries no bearer.
      if(invite.find('#')==std::string::npos)root.EditInvite(invite);
      root.Accept(editor.View());
      root.SyncAccountLayout();
      auto options=update_options.value_or(EditorUpdateOptions{});
      if(options.profile.empty())options.profile=session_profile;
      if(options.provider_uid.empty())options.provider_uid=root.deployment->provider_uid;
      options.executable=executable_revision;
      if(!options.flush_profile)options.flush_profile=flush_profile;
      bitmap_profile=options.profile;
      editor_deferred=std::filesystem::is_regular_file(options.profile/"local"/"installed.bin");
      updates=std::make_unique<EditorUpdateSession>(std::move(options),[this]{UpdateChanged();});
      UpdateOnModel(updates->View(),*root.domain);
      registration_parent=root.deployment->registration_parent_uid;
      // Construct and initialize the collector before starting any SDK
      // participant. Its lifetime covers retries of every functional context.
      telemetry_owner=std::make_unique<ProcessTelemetryOwner>(
          session_profile/"local"/"process-telemetry",registration_parent);
      if(!editor_deferred)StartEditor(root);
      updates->Start();
    };
    hooks.persist = [this](EditorUi& root) { return Persist(root) ? 0 : 1; };
    // UI-local presentation state is an ordinary independent RAM partition.
    int result = RunClientLocalApplicationModelSession(user, local, backing,
        constants, RootId(), runtime,
        [this](auto) { if (!stopping.load()) changed(); }, hooks);
    if (result != 0) std::abort();
    active_local = nullptr;
    active_backing = nullptr;
  }
};
Session::Session(std::filesystem::path profile, std::string name, bool host,
                 std::string invite, std::function<void()> changed,
                 EditorSession::PrepareProfile prepare,
                 EditorSession::FlushProfile flush,
                 EditorSession::AdaptersFactory adapters)
    : impl_{std::make_unique<Impl>(std::move(profile), std::move(name), host,
          std::move(invite), std::move(changed), std::move(prepare), std::move(flush), std::move(adapters))} {}
Session::~Session() { Stop(); }
void Session::SetPublicationDiagnostics(
    std::function<void(std::vector<std::uint8_t> const&)> capture,
    std::function<void(std::vector<std::uint8_t>&)> fault) {
  if (impl_->started) std::abort();
  impl_->capture = std::move(capture); impl_->fault = std::move(fault);
}
void Session::ConfigureMailbox(std::string service_uid) { if(impl_->started)std::abort();impl_->mailbox_override=std::move(service_uid); }
void Session::ConfigurePush(std::string service_uid) { if(impl_->started)std::abort();impl_->push_override=std::move(service_uid); }
void Session::UpdatePushToken(std::string provider,std::string address) {
  std::lock_guard lock{impl_->push_input_mutex};
  if(impl_->push_started)impl_->editor.UpdatePushToken(std::move(provider),std::move(address));
  else{impl_->pending_push_provider=std::move(provider);impl_->pending_push_address=std::move(address);impl_->pending_push_remove=false;}
}
void Session::RemovePushToken() {
  std::lock_guard lock{impl_->push_input_mutex};
  if(impl_->push_started)impl_->editor.RemovePushToken();
  else{impl_->pending_push_address.clear();impl_->pending_push_remove=true;}
}
void Session::ConfigureAccounts(std::string service_uid) { if(impl_->started)std::abort();impl_->accounts_override=std::move(service_uid); }
void Session::ConfigureUpdates(EditorUpdateOptions options){
  if(impl_->started)std::abort();
  impl_->executable_revision=options.executable;impl_->update_options=std::move(options);
}
void Session::SetExecutableRevision(unsigned revision){if(impl_->started)std::abort();impl_->executable_revision=revision;}
void Session::Checkpoint(std::function<void(bool)> completion) {
  if (impl_->stopping.load() || !impl_->started) { completion(false); return; }
  auto shared = std::make_shared<std::function<void(bool)>>(std::move(completion));
  if (!impl_->runtime.TryPost([this, shared](ae::Domain& domain) {
    if (!impl_->Persist(*domain.Find(RootId()).as<EditorUi>())) { (*shared)(false); return; }
    impl_->editor.Checkpoint(*shared);
  })) (*shared)(false);
}
void Session::RemountPresentation() { if (impl_->ui) impl_->ui->RemountPresentation(); }
void Session::Start() {
  if (impl_->started || impl_->stopping.load()) return;
  impl_->started = true;
  impl_->worker = std::thread{[this] { impl_->Run(); }};
}
void Session::Stop() {
  if (impl_->stopping.exchange(true) || !impl_->started) return;
  impl_->runtime.SyncPost([](ae::Domain&) {});
  if(impl_->debug_writer.joinable())impl_->debug_writer.join();
  if(impl_->updates)impl_->updates->Stop();
  impl_->editor.Stop();
  impl_->runtime.AbandonUnconsumedPublicationsForTeardown();
  impl_->worker.join();
  impl_->telemetry_owner.reset();
  impl_->ui.reset();
}
bool Session::ApplyPublication(void* host) {
  if (impl_->stopping.load()) return false;
  std::vector<std::uint8_t> bytes;
  if(impl_->pending_ui){
    {std::lock_guard lock{impl_->debug_pending_mutex};
      if(!impl_->pending_ui->done)return false;
      bytes=impl_->pending_ui->saved?std::move(impl_->pending_ui->ingress):std::move(impl_->pending_ui->original);
    }
    if(impl_->debug_writer.joinable())impl_->debug_writer.join();
    bool failed=!impl_->pending_ui->saved;impl_->pending_ui.reset();
    if(failed)impl_->runtime.TryPost([](ae::Domain& domain){domain.Find(RootId()).as<EditorUi>()->DiagnosticResult("Could not durably record UI ingress; fault was not applied");});
  }else{
    bytes=impl_->runtime.TakePublishedCopyForUiApply();
    if(bytes.empty())return false;
    if(impl_->capture)impl_->capture(bytes);
    auto pending=std::make_unique<Impl::PendingUiPublication>();pending->original=bytes;
    if(impl_->fault)impl_->fault(bytes);
    pending->faulted=impl_->ui_fault_armed.exchange(false);
    if(pending->faulted&&bytes.size()>1)bytes.resize(bytes.size()/2);
    pending->ingress=std::move(bytes);
    EditorDebugRecord record;record.id=NewEditorDebugId();record.source="ui-publication";
    record.scenario=pending->faulted?"local-ui-publication-fault":"native-ui-before-apply";
    if(pending->faulted)record.failure="Intentional truncated native UI publication";
    record.target=RootId();record.event_or_publication=pending->ingress;
    if(impl_->ui){ByteSink before;SerializeInitialPublication(impl_->ui->root(),before);record.before=std::move(before.bytes);}
    auto* writing=pending.get();impl_->pending_ui=std::move(pending);
    impl_->debug_writer=std::thread{[owner=impl_.get(),writing,record=std::move(record)]()mutable{
      bool saved=owner->RecordDebug(std::move(record));
      {std::lock_guard lock{owner->debug_pending_mutex};writing->saved=saved;writing->done=true;}
      if(!owner->stopping.load())owner->changed();
    }};
    return false;
  }
  if (!impl_->ui) impl_->ui = std::make_unique<ApplicationUiSession>(bytes, host, impl_->proxy,
      [profile=impl_->bitmap_profile](ae::Obj& root){static_cast<EditorUi&>(root).logo->bitmap_profile=profile;});
  else impl_->ui->ApplyStructural(bytes);
  impl_->runtime.NotifyPublicationConsumed();
  return true;
}
EditorUi const* Session::Mirror() const {
  return impl_->ui ? &static_cast<EditorUi const&>(impl_->ui->root()) : nullptr;
}
ModelObjectProxy& Session::Proxy() { return impl_->proxy; }
std::string Session::PrivateInvitation()const{return impl_->editor.View().invite;}
bool Session::CaptureLocal(std::vector<std::uint8_t>& bytes,std::filesystem::path* file){
  if(!impl_->ui||impl_->stopping.load())return false;bool saved=false;
  impl_->runtime.SyncPost([&](ae::Domain& domain){saved=impl_->SaveLocalRoots(*domain.Find(RootId()).as<EditorUi>())&&SerializeUserStorage(*impl_->active_local,bytes);});
  if(saved&&file)*file=impl_->ui_profile/"local"/"user.bin";return saved;
}
}
