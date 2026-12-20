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
#include <deque>
#include <condition_variable>
#include "editor_debug_replay.h"
#include "editor_ui_user.h"
#include "editor_process_telemetry.h"
#include "editor_endpoint.h"
#include "apptraverse/aether_connection.h"
#include "apptraverse/application_model_runtime.h"
#include "apptraverse/application_ui_session.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_graph.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/single_file_user_storage.h"
#include "generated/editor_ui_supply.h"

namespace apptraverse::example::shared_editor::gui {
namespace {
void StartupStage(char const* token){std::string line="EditorStartup ";line+=token;line+='\n';WriteFatalStderr(line.c_str());}
using ProcessTelemetryOwner = EditorProcessTelemetryOwner;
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
                     return MakeAetherConnectionAdapters(path, kEditorGuiClientName,{},false,true,{},registration_parent);
                   }}} {
    if(auto path=std::getenv("APPTRAVERSE_EDITOR_GOOGLE_PYTHON"))google_options.python=std::filesystem::u8path(path);
    if(auto path=std::getenv("APPTRAVERSE_EDITOR_GOOGLE_HELPER"))google_options.helper=std::filesystem::u8path(path);
  }
  bool host{}, started{}, initial_action{}, offline_audit{};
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
  bool UsesManagedUpdates() const { return !offline_audit && update_options.has_value(); }
  GoogleBrowserOptions google_options;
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
  std::string debug_locale{"en"};
  unsigned debug_release{},debug_executable{};
  std::atomic<std::uint64_t> debug_sequence{};
  bool debug_index_loaded{};
  std::atomic<bool> ui_fault_armed{false};
  struct PendingUiPublication{
    std::vector<std::uint8_t> original,ingress;
    bool done{},saved{};
  };
  std::unique_ptr<PendingUiPublication> pending_ui;
  std::thread debug_writer;
  struct DebugJob{PendingUiPublication* writing;EditorDebugRecord record;bool initial;};
  std::mutex debug_jobs_mutex;
  std::condition_variable debug_jobs_ready;
  std::deque<DebugJob> debug_jobs;
  bool debug_writer_stopping{};
  std::vector<std::uint8_t> ui_checkpoint;
  std::mutex updates_mutex;
  std::deque<EditorUpdateView> pending_updates;
  bool update_work_queued{};
  void QueueDebugWrite(PendingUiPublication* writing,EditorDebugRecord record,bool initial){
    if(!debug_writer.joinable())debug_writer=std::thread{[this]{
      for(;;){
        DebugJob job;
        {std::unique_lock lock{debug_jobs_mutex};debug_jobs_ready.wait(lock,[this]{return debug_writer_stopping||!debug_jobs.empty();});
          if(debug_jobs.empty())return;job=std::move(debug_jobs.front());debug_jobs.pop_front();}
        bool saved=RecordDebug(std::move(job.record));
        if(job.initial)StartupStage(saved?"ui-recording-durable":"ui-recording-failed");
        {std::lock_guard lock{debug_pending_mutex};job.writing->saved=saved;job.writing->done=true;}
        if(!stopping.load())changed();
      }
    }};
    {std::lock_guard lock{debug_jobs_mutex};debug_jobs.push_back({writing,std::move(record),initial});}
    debug_jobs_ready.notify_one();
  }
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
  void DiagnosticAction(unsigned action,EditorUi& current){
    if(!Persist(current)){current.DiagnosticResult("Could not checkpoint UI state before diagnostics");return;}
    if(action==kCrashModel){editor.CrashModel();return;}
    if(action==kCrashDecode){ui_fault_armed=true;return;}
    if(action==kCrashUi){
      auto prepare=[this](bool saved){
        runtime.TryPost([this,saved](ae::Domain& domain){
          auto* root=domain.Find(RootId()).as<EditorUi>();
          if(!saved||!Persist(*root)){root->DiagnosticResult("Could not checkpoint before the UI logic fault");return;}
          auto event=CrashUiLogicEvent::ptr::Create(ae::CreateWith{domain});
          for(auto const& window:root->device_state->windows)if(window.window_id==RootId())event->width=window.frame_dip.width;
          event->trigger_width=event->width;
          EditorDebugRecord record;record.id=NewEditorDebugId();record.source="native-crash";record.scenario="ui-logic-event";
          record.failure="Intentional UI logic viewport condition";record.target=RootId();
          ByteSink before;SerializeInitialPublication(*root,before);record.before=std::move(before.bytes);
          if(!SerializeSharedGraph(*event,record.event_or_publication)||!RecordDebug(std::move(record))){root->DiagnosticResult("Could not store UI logic fault ingress");return;}
          root->ArmUiLogicFault();root->Commit(event);
        });
      };
      if(editor.View().in_room)editor.Checkpoint(std::move(prepare));else prepare(true);
      return;
    }
    if(action==kReplayFault){
      EditorDebugRecord record;
      if(!ReadEditorDebugRecord(DebugFile("last-fault.atd"),record)||!ReplayEditorDebugRecord(record))
        runtime.TryPost([](ae::Domain& domain){domain.Find(RootId()).as<EditorUi>()->DiagnosticResult("No replayable local fault recording");});
    }
  }
  ae::RamDomainStorage* active_local{};
  ae::RamDomainStorage* active_user{};
  EditorUiUserRoot::ptr ui_user;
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
  bool Persist(EditorUi& root){
    ae::RamDomainStorage user;
    bool user_saved=!ui_user.is_valid()||(SaveEditorUiUser(*ui_user,*active_user,user)&&SaveUserStorageFile(user,ui_profile));
    return user_saved&&SaveLocalRoots(root)&&SaveUserStorageFile(*active_local,ui_profile/"local");
  }
  void PresentControlClone(EditorUi& root){
    if(!root.release_definition.is_valid())return;
    if(!ui_user.is_valid()){
      if(active_user->state.contains(UiUserRootId()))ui_user=LoadApplication<EditorUiUserRoot>(*root.domain,UiUserRootId());
      else{
        ui_user=EditorUiUserRoot::ptr::Create(ae::CreateWith{*root.domain}.with_id(UiUserRootId()));
        InitializeRuntimeNode(*ui_user);
      }
      ui_user->SetImmediateEventCompaction(true);
    }
    if(!ui_user->control.is_valid()){
      auto clone=CloneEditorControlPrefab(*root.domain);if(!clone.is_valid())std::abort();
      ui_user->Adopt(clone);ui_user->SetLabel("My shared document");
    }
    if(!UpgradeEditorControlClone(*root.domain,*ui_user->control))std::abort();
    root.AcceptControlClone(ui_user->control);
  }
  void Changed() {
    auto view = editor.View();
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
    bool supply_changed=false;
    {std::lock_guard lock{debug_metadata_mutex};debug_locale=value.locale;debug_release=value.installed_release;debug_executable=value.executable;}
    auto* root=domain.Find(RootId()).as<EditorUi>();
    auto definition=root->release_definition;
    if(!value.native_supply.empty()&&value.native_supply!=adopted_supply){
      if(!AdoptEditorReleaseSupply(*active_backing,domain,value.native_supply,definition)){
        value.ready=false;deployed=false;value.status="Could not adopt the native editor release";
      }else{adopted_supply=value.native_supply;supply_changed=true;}
    }
    root->AcceptUpdate(std::move(value),std::move(definition));
    if(supply_changed||(!ui_user.is_valid()&&root->release_definition.is_valid()))PresentControlClone(*root);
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
    editor.ConfigureGoogle(google_options);
    editor.Start();editor_started=true;
    EditorDebugRecord record;std::string accepted;
    if(ReadEditorDebugRecord(DebugFile("last-fault.atd"),record)&&
        (!ReadEditorDebugReceipt(DebugFile("delivered.atr"),accepted)||accepted!=record.id)){
      auto id=record.id;
      editor.SendDebugRecord(std::move(record),[this,id=std::move(id)](bool delivered){
        if(delivered){std::lock_guard lock{debug_io_mutex};
          delivered=WriteEditorDebugReceipt(DebugFile("delivered.atr"),id)&&(!flush_profile||flush_profile());}
        if(delivered)runtime.TryPost([](ae::Domain& domain){domain.Find(RootId()).as<EditorUi>()->DiagnosticResult("Diagnostic delivered and receipted");});
      });
    }
    std::lock_guard lock{push_input_mutex};push_started=true;
    if(pending_push_remove)editor.RemovePushToken();
    else if(!pending_push_address.empty())editor.UpdatePushToken(std::move(pending_push_provider),std::move(pending_push_address));
    pending_push_remove=false;
  }
  void UpdateChanged(){
    auto value=updates->View();
    auto progress=[](EditorUpdateView const& view){return !view.downloads.empty()&&std::all_of(view.downloads.begin(),view.downloads.end(),[](auto const& file){return file.phase=="progress";});};
    {std::lock_guard lock{updates_mutex};
      if(!pending_updates.empty()&&progress(pending_updates.back())&&progress(value))pending_updates.back()=std::move(value);
      else pending_updates.push_back(std::move(value));
      if(update_work_queued)return;update_work_queued=true;
    }
    (void)runtime.TryPost([this](ae::Domain& domain){DrainUpdateView(domain);});
  }
  void DrainUpdateView(ae::Domain& domain){
    EditorUpdateView value;{std::lock_guard lock{updates_mutex};value=std::move(pending_updates.front());pending_updates.pop_front();}
    UpdateOnModel(std::move(value),domain);
    {std::lock_guard lock{updates_mutex};if(pending_updates.empty()){update_work_queued=false;return;}}
    // Yield between preserved policy transitions so native control commands
    // already queued behind this publication run before the next update view.
    (void)runtime.TryPost([this](ae::Domain& next){DrainUpdateView(next);});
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
    StartupStage("model-thread-entered");
    ae::RamDomainStorage user, local, backing;
    // Ordinary executables consume the versioned host-produced native supply,
    // including Debug. Distillation remains an explicit exporter/CLI operation.
    InstallEmbeddedDistilledBacking(backing, embedded_distilled::shared_editor_ui::kEmbeddedGraph);
    StartupStage("ui-backing-ready");
    std::set<ae::ObjId> constants;
    for (auto id : CollectStoredObjectIds(backing))
      if (backing.IsConstantObject(id)) constants.insert(id);
    if (UsesManagedUpdates() && !LoadUserStorageFile(user, ui_profile)) {
      WriteFatalStderr("Could not load the managed SharedEditor UI USER profile\n");
      std::abort();
    }
    if (!LoadUserStorageFile(local, ui_profile / "local")) {
      WriteFatalStderr("Could not load the SharedEditor UI LOCAL profile\n");
      std::abort();
    }
    active_user=&user;
    active_local = &local;
    active_backing = &backing;
    local_roots = CollectClientLocalRoots(backing);
    ApplicationModelSessionHooks<EditorUi> hooks;
    hooks.prepare = [this](EditorUi& root) {
      StartupStage("model-root-loaded");
      PrepareUiDevice(root);
      root.SetImmediateEventCompaction(true);
      auto title = ui::SetUiLocalizationSlotUtf8Event::ptr::Create(ae::CreateWith{*root.domain});
      title->slot_index = 0;
      title->utf8 = "SharedNode Editor - " + display_name;
      root.presenter->title->Commit(title);
      root.edit = [this](auto revision, std::string text, auto sequence) { editor.EditText(revision, std::move(text), sequence); };
      root.native_append = [this](auto revision, std::string text, auto sequence) {
        editor.EditText(revision, std::move(text), sequence, true);
      };
      root.caret = [this](auto revision, auto start, auto end) { editor.MoveCaret(revision, start, end); };
      root.join = [this](std::string host_id) { editor.JoinRoom(std::move(host_id)); };
      root.undo = [this] { editor.Undo(); };
      root.redo = [this] { editor.Redo(); };
      root.authenticate = [this](bool create, std::string email, std::string password) {
        editor.Authenticate(create, std::move(email), std::move(password));
      };
      root.google_login = [this](bool link) { editor.LoginWithGoogle(link); };
      root.sign_out = [this] { editor.SignOut(); };
      root.invite_user = [this](std::string email) { editor.CreateInvite(std::move(email)); };
      root.update_action=[this](unsigned action,std::string argument){UpdateAction(action,std::move(argument));};
      root.diagnostic_action=[this,&root](unsigned action){DiagnosticAction(action,root);};
      root.edit_prefab_label=[this,&root](std::string label){ui_user->SetLabel(std::move(label));root.AcceptControlClone(ui_user->control);};
      if (offline_audit) {
        root.Accept(editor.View());
        root.SyncAccountLayout();
        editor.EnableOfflineAudit();
        editor.Start();
        editor_started = true;
        StartupStage("offline-audit-started");
        return;
      }
      root.EnableDiagnostics();
      editor.SetFaultRecorder([this](EditorDebugRecord const& record){return RecordDebug(record);});
      // An actionable invite is runtime-only; the UI mirror carries no bearer.
      if(invite.find('#')==std::string::npos)root.EditInvite(invite);
      root.Accept(editor.View());
      root.SyncAccountLayout();
      if (UsesManagedUpdates()) {
        auto options = *update_options;
        if (options.profile.empty()) options.profile = session_profile;
        if (options.provider_uid.empty()) options.provider_uid = root.deployment->provider_uid;
        options.executable = executable_revision;
        options.registration_parent_uid = root.deployment->registration_parent_uid;
        if (!options.flush_profile) options.flush_profile = flush_profile;
        bitmap_profile = options.profile;
        editor_deferred = std::filesystem::is_regular_file(options.profile / "local" / "installed.bin");
        updates = std::make_unique<EditorUpdateSession>(std::move(options), [this] { UpdateChanged(); });
        UpdateOnModel(updates->View(), *root.domain);
      }
      registration_parent=root.deployment->registration_parent_uid;
      // Construct and initialize the collector before starting any SDK
      // participant. Its lifetime covers retries of every functional context.
      telemetry_owner=std::make_unique<ProcessTelemetryOwner>(
          session_profile/"local"/"process-telemetry",registration_parent);
      StartupStage("collector-ready");
      if(!editor_deferred)StartEditor(root);
      if (updates) updates->Start();
      StartupStage("services-started");
    };
    hooks.persist = [this](EditorUi& root) {bool saved=Persist(root);ui_user.Reset();return saved?0:1;};
    // UI-local presentation state is an ordinary independent RAM partition.
    int result = RunClientLocalApplicationModelSession(user, local, backing,
        constants, RootId(), runtime,
        [this](auto kind) {if(kind==ApplicationPublicationKind::Initial)StartupStage("model-initial-published");if (!stopping.load()) changed(); }, hooks);
    if (result != 0) std::abort();
    active_local = nullptr;
    active_user=nullptr;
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
void Session::SetTelemetryBuild(EditorTelemetryBuild build){impl_->editor.SetTelemetryBuild(std::move(build));}
void Session::ConfigureAccounts(std::string service_uid) { if(impl_->started)std::abort();impl_->accounts_override=std::move(service_uid); }
void Session::ConfigureGoogle(GoogleBrowserOptions options){
  if(impl_->started)std::abort();
  if(options.python.empty())options.python=impl_->google_options.python;
  if(options.helper.empty())options.helper=impl_->google_options.helper;
  impl_->google_options=std::move(options);
}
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
void Session::EnableOfflineAudit() {
  if (impl_->started) std::abort();
  impl_->offline_audit = true;
}
void Session::EnableNativeInputBatching() {
  if (impl_->started) std::abort();
  impl_->editor.EnableNativeInputBatching();
}
void Session::Start() {
  if (impl_->started || impl_->stopping.load()) return;
  impl_->debug_executable = impl_->executable_revision;
  impl_->started = true;
  impl_->worker = std::thread{[this] { impl_->Run(); }};
}
void Session::Stop() {
  if (impl_->stopping.exchange(true) || !impl_->started) return;
  impl_->runtime.SyncPost([](ae::Domain&) {});
  if(impl_->debug_writer.joinable()){
    {std::lock_guard lock{impl_->debug_jobs_mutex};impl_->debug_writer_stopping=true;}
    impl_->debug_jobs_ready.notify_one();impl_->debug_writer.join();
  }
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
    bool failed=!impl_->pending_ui->saved;impl_->pending_ui.reset();
    if(failed)impl_->runtime.TryPost([](ae::Domain& domain){domain.Find(RootId()).as<EditorUi>()->DiagnosticResult("Could not durably record UI ingress; fault was not applied");});
  }else{
    bytes=impl_->runtime.TakePublishedCopyForUiApply();
    if(bytes.empty())return false;
    if(impl_->capture)impl_->capture(bytes);
    bool const faulted = impl_->ui_fault_armed.exchange(false);
    // Managed acceptance records ingress continuously. Ordinary S0 UI
    // observations publish from RAM, including offline model audits.
    if (impl_->UsesManagedUpdates() || impl_->fault || faulted) {
      auto pending = std::make_unique<Impl::PendingUiPublication>();
      pending->original = bytes;
      if (impl_->fault) impl_->fault(bytes);
      if (faulted && bytes.size() > 1) bytes.resize(bytes.size() / 2);
      pending->ingress = std::move(bytes);
      EditorDebugRecord record;
      record.id = NewEditorDebugId();
      record.source = "ui-publication";
      record.scenario = faulted ? "local-ui-publication-fault" : "native-ui-before-apply";
      if (faulted) record.failure = "Intentional truncated native UI publication";
      record.target = RootId();
      record.event_or_publication = pending->ingress;
      record.before = impl_->ui_checkpoint;
      auto* writing = pending.get();
      impl_->pending_ui = std::move(pending);
      bool const initial = !impl_->ui;
      if (initial) StartupStage("ui-recording-started");
      impl_->QueueDebugWrite(writing, std::move(record), initial);
      return false;
    }
  }
  if (!impl_->ui){impl_->ui = std::make_unique<ApplicationUiSession>(bytes, host, impl_->proxy,
      [profile=impl_->bitmap_profile](ae::Obj& root){static_cast<EditorUi&>(root).logo->bitmap_profile=profile;});impl_->ui_checkpoint=bytes;}
  else{impl_->ui->ApplyStructural(bytes);if(!InitialCheckpointFromStructuralRoot(bytes,RootId(),impl_->ui_checkpoint))std::abort();}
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
