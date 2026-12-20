#include "editor_update.h"
#include "../update_lab/download.h"
#include "../update_lab/install.h"
#include <atomic>
#include <algorithm>
#include <map>
#include <condition_variable>
#include <deque>
#include <future>
#include <mutex>
#include <thread>
#include "apptraverse/runtime_node.h"
#include "apptraverse/single_file_user_storage.h"

namespace apptraverse::example::shared_editor {
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
constexpr bool kNativeBitmapPreparation = true;
#else
constexpr bool kNativeBitmapPreparation = false;
#endif

namespace {
using namespace update_lab;
constexpr ae::ObjId kPreferences{0x7e210001}, kTransfer{0x7e210002};
struct Preferences {
  InstalledImage installed{};
  std::string locale;
  UpdatePlan candidate{};
  bool candidate_ready{};
  AE_REFLECT_MEMBERS(installed, locale, candidate, candidate_ready)
};
// Shared Editor's S0 predates device presets. Keep exactly the published
// field layout when it uses the updated shared delivery client.
struct StoredPreferencesV0 {
  InstalledImageV2 installed{};
  std::string locale;
  UpdatePlanV2 candidate{};
  bool candidate_ready{};
  AE_REFLECT_MEMBERS(installed, locale, candidate, candidate_ready)
  Preferences Expand() && {
    return {UpgradeImage(std::move(installed)), std::move(locale), UpgradePlan(std::move(candidate)), candidate_ready};
  }
};
StoredPreferencesV0 ForStorage(Preferences const& value) {
  return {UnprofiledImage(value.installed), value.locale, UnprofiledPlan(value.candidate), value.candidate_ready};
}
class PreferencesEvent;
class DesiredLocaleEvent;
class PreferencesNode : public NodeFor<PreferencesNode> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::UpdatePreferences", PreferencesNode, Node, 1)
 protected: PreferencesNode() = default;
 public:
  explicit PreferencesNode(ae::ObjProp p) : NodeFor{p} {}
  Preferences value;
  std::string desired_locale;
  AE_OBJECT_REFLECT(AE_MMBR(value), AE_MMBR(desired_locale))
  template<class D> void Load(ae::Version<0>, D& d) {
    StoredPreferencesV0 stored; d(base_, stored); value = std::move(stored).Expand(); desired_locale.clear();
  }
  template<class D> void Save(ae::Version<0>, D& d) const { auto stored = ForStorage(value); d(base_, stored); }
  template<class D> void Load(ae::Version<1>, D& d) { d(base_, desired_locale); }
  template<class D> void Save(ae::Version<1>, D& d) const { d(base_, desired_locale); }
  void Apply(PreferencesEvent const&);
  void Apply(DesiredLocaleEvent const&);
};
class PreferencesEvent : public EventFor<PreferencesNode, PreferencesEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::UpdatePreferencesEvent", PreferencesEvent, Event, 0)
 protected: PreferencesEvent() = default;
 public:
  explicit PreferencesEvent(ae::ObjProp p) : EventFor{p} {}
  Preferences next;
  AE_OBJECT_REFLECT(AE_MMBR(next))
  template<class D> void Load(ae::Version<0>, D& d) {
    StoredPreferencesV0 stored; d(base_, stored); next = std::move(stored).Expand();
  }
  template<class D> void Save(ae::Version<0>, D& d) const { auto stored = ForStorage(next); d(base_, stored); }
};
void PreferencesNode::Apply(PreferencesEvent const& event) {
  value = event.next; NoteMaterializedChange();
}
class DesiredLocaleEvent : public EventFor<PreferencesNode, DesiredLocaleEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::DesiredLocaleEvent", DesiredLocaleEvent, Event, 0)
 protected: DesiredLocaleEvent() = default;
 public:
  explicit DesiredLocaleEvent(ae::ObjProp p) : EventFor{p} {}
  std::string locale;
  AE_OBJECT_REFLECT(AE_MMBR(locale))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, locale); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, locale); }
};
void PreferencesNode::Apply(DesiredLocaleEvent const& event) {
  desired_locale = event.locale; NoteMaterializedChange();
}
class TransferEvent;
class TransferNode : public NodeFor<TransferNode, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::UpdateDownload", TransferNode, ClientLocalState, 0)
 protected: TransferNode() = default;
 public:
  explicit TransferNode(ae::ObjProp p) : NodeFor{p} {}
  DownloadSnapshot state;
  AE_OBJECT_REFLECT(AE_MMBR(state))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, state); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, state); }
  void Apply(TransferEvent const&);
};
class TransferEvent : public EventFor<TransferNode, TransferEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::UpdateDownloadEvent", TransferEvent, Event, 0)
 protected: TransferEvent() = default;
 public:
  explicit TransferEvent(ae::ObjProp p) : EventFor{p} {}
  DownloadSnapshot next;
  AE_OBJECT_REFLECT(AE_MMBR(next))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, next); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, next); }
};
void TransferNode::Apply(TransferEvent const& event) {
  state = event.next; NoteMaterializedChange();
}
APPTRAVERSE_REGISTER(PreferencesNode);
APPTRAVERSE_REGISTER(PreferencesEvent);
APPTRAVERSE_REGISTER(DesiredLocaleEvent);
APPTRAVERSE_REGISTER(TransferNode);
APPTRAVERSE_REGISTER(TransferEvent);

Release InitialRelease() {
  return {0, 0, "supply/0", {{"en", "", EditorLocaleId("en").id(), 0},
                             {"ru", LanguageId(0, "ru"), EditorLocaleId("ru").id(), 0}}};
}
}

struct EditorUpdateSession::Impl {
  EditorUpdateOptions options;
  Changed changed;
  std::atomic<bool> closing{false};
  std::mutex commands_mutex, view_mutex;
  std::condition_variable command_ready;
  std::deque<std::function<void()>> commands;
  std::thread thread;
  EditorUpdateView view;
  // Publication cache only: immutable installed supply/localization are not
  // decoded and reserialized for each durable byte-progress Event.
  bool presentation_valid{};
  unsigned presentation_release{};
  std::string presentation_supply_id, presentation_locale;
  std::map<std::string, unsigned> presentation_resources;
  std::vector<std::string> presentation_text;
  std::vector<std::uint8_t> presentation_native;
  ae::RamDomainStorage preferences_store, transfer_store;
  std::unique_ptr<ae::Domain> preferences_domain, transfer_domain;
  PreferencesNode::ptr preferences;
  TransferNode::ptr transfer;
  std::unique_ptr<TransferWorker> worker, preview;
  std::unique_ptr<FileLock> lock;
  std::uint64_t preview_epoch{};
  std::vector<unsigned> available;
  std::string status;
  bool failed{}, restart{}, resume_activation{};

  Impl(EditorUpdateOptions configured, Changed callback)
      : options{std::move(configured)}, changed{std::move(callback)} {}
  void Post(std::function<void()> command) {
    if (closing.load()) return;
    { std::lock_guard guard{commands_mutex}; commands.push_back(std::move(command)); }
    command_ready.notify_one();
  }
  bool Save() {
    preferences.Save(); transfer.Save();
    return SaveUserStorageFile(preferences_store, options.profile) &&
        SaveUserStorageFile(transfer_store, options.profile / "local") &&
        (!options.flush_profile || options.flush_profile());
  }
  void Error(std::string text) { failed = true; status = std::move(text); Publish(); }
  void SetPreferences(Preferences next) {
    auto event = PreferencesEvent::ptr::Create(ae::CreateWith{*preferences_domain});
    event->next = std::move(next); preferences->Commit(event);
  }
  void SetDesired(std::string locale) {
    auto event = DesiredLocaleEvent::ptr::Create(ae::CreateWith{*preferences_domain});
    event->locale = std::move(locale); preferences->Commit(event);
  }
  void SetTransfer(DownloadSnapshot state) {
    auto event = TransferEvent::ptr::Create(ae::CreateWith{*transfer_domain});
    event->next = std::move(state); transfer->Commit(event);
  }
  bool Compose(ae::RamDomainStorage& backing, ReleaseDefinition::ptr& definition,
               std::unique_ptr<ae::Domain>& domain) {
    unsigned revision = 0;
    auto const& installed = preferences->value.installed;
    if (installed.release.executable != options.executable ||
        !LoadCachedState(Cache(options.profile), installed.release.supply, backing, revision) ||
        revision != installed.release.id) return false;
    for (auto const& [locale, version] : installed.resources) {
      auto resource = FindLanguage(installed.release, locale);
      if (!resource || resource->revision != version) return false;
      if (resource->full.empty()) continue;
      ae::RamDomainStorage part;
      if (!LoadCachedState(Cache(options.profile), resource->full, part, revision) ||
          revision != resource->revision) return false;
      for (auto const& [id, state] : part.state) backing.state[id] = state;
      for (auto const& [id, scope] : part.object_scopes) backing.object_scopes[id] = scope;
    }
    domain = std::make_unique<ae::Domain>(backing);
    ae::DomainGraph graph{domain.get()};
    auto loaded = graph.LoadRoot(kEditorReleaseId);
    if (!loaded || loaded->GetClassId() != ReleaseDefinition::kClassId) return false;
    definition = ReleaseDefinition::ptr{domain.get(), kEditorReleaseId, {}, loaded};
    return true;
  }
  bool RefreshPresentation() {
    auto const& pref = preferences->value;
    if (presentation_valid && presentation_release == pref.installed.release.id &&
        presentation_supply_id == pref.installed.release.supply && presentation_locale == pref.locale &&
        presentation_resources == pref.installed.resources) return true;
    ae::RamDomainStorage backing; std::unique_ptr<ae::Domain> domain; ReleaseDefinition::ptr definition;
    if (!Compose(backing, definition, domain)) return false;
    auto localized = ReleaseLocalization::ptr::Declare(ae::CreateWith{*domain}.with_id(EditorLocaleId(pref.locale))).Load();
    if (!localized || localized->locale != pref.locale) return false;
    std::vector<std::uint8_t> native;
    if (!SerializeNativeStorage(backing, native)) return false;
    presentation_release = pref.installed.release.id;
    presentation_supply_id = pref.installed.release.supply;
    presentation_locale = pref.locale; presentation_resources = pref.installed.resources;
    presentation_text = localized->text; presentation_native = std::move(native); presentation_valid = true;
    return true;
  }
  void Publish() {
    EditorUpdateView next;
    next.status = status;
    next.executable = options.executable;
    next.available_releases = available;
    next.restart_required = restart;
    if (preferences.is_valid()) {
      auto const& pref = preferences->value;
      next.installed_release = pref.installed.release.id;
      next.locale = pref.locale;
      next.desired_locale = preferences->desired_locale;
      next.candidate_ready = pref.candidate_ready;
      next.candidate_release = pref.candidate.image.release.id;
      next.candidate_executable = pref.candidate.executable;
      next.can_switch = pref.candidate_ready && pref.candidate.executable == options.executable;
      next.available_locales.clear();
      for (auto const& locale : pref.installed.release.languages) next.available_locales.push_back(locale.locale);
      for (auto const& locale : pref.installed.release.languages)
        if (locale.full.empty() || pref.installed.resources.contains(locale.locale))
          next.installed_locales.push_back(locale.locale);
      if (RefreshPresentation()) {
        next.text = presentation_text; next.native_supply = presentation_native; next.ready = !failed;
      }
    }
    if (transfer.is_valid()) {
      auto const& state = transfer->state;
      for (auto const& file : state.files) {
        if (std::find(state.requested.begin(), state.requested.end(), file.id) == state.requested.end()) continue;
        next.downloads.push_back({file.id, file.id, state.phase, state.message, file.received, file.size});
      }
      if (next.downloads.empty() && state.phase != "idle")
        next.downloads.push_back({"request", "R" + std::to_string(state.intent.release) + " / " + state.intent.language,
                                 state.phase, state.message, 0, 0});
    }
    { std::lock_guard guard{view_mutex}; if (next == view) return; view = std::move(next); }
    if (changed) changed();
  }
  bool Report(DownloadSnapshot state) {
    if (closing.load()) return false;
    auto answer = std::make_shared<std::promise<bool>>();
    auto result = answer->get_future();
    Post([this, answer, state = std::move(state)]() mutable {
      bool accepted = !failed && transfer.is_valid() && state.epoch == transfer->state.epoch;
      if (accepted) {
        SetTransfer(std::move(state)); accepted = Save();
        if (!accepted) status = "Could not persist download progress";
        Publish();
      }
      answer->set_value(accepted);
    });
    while (result.wait_for(std::chrono::milliseconds{20}) != std::future_status::ready)
      if (closing.load()) return false;
    return result.get();
  }
  bool RejectOlderRelease(unsigned release) {
    if (release >= preferences->value.installed.release.id) return false;
    status = "Older releases require a retained local installation";
    Publish();
    return true;
  }
  void Request(Intent intent, bool prepared = false) {
    if (failed || restart || RejectOlderRelease(intent.release)) return;
    auto state = transfer->state;
    ++state.epoch; state.intent = std::move(intent); state.phase = "queued";
    state.message.clear(); state.requested.clear();
    SetTransfer(state);
    if (!Save()) { Error("Could not save download intent"); return; }
    worker->Begin({state, preferences->value.installed, options.executable,
                    options.bytes_per_second, false, prepared});
    Publish();
  }
  void Refresh() {
    if (failed) return;
    auto state = transfer->state;
    state.epoch = ++preview_epoch;
    state.intent = {kLatest, preferences->value.locale};
    preview->Begin({state, preferences->value.installed, options.executable, 0, true, false});
    status = "Checking for updates"; Publish();
  }
  void Activate(UpdatePlan const& plan) {
    if (RejectOlderRelease(plan.image.release.id)) return;
    auto next = preferences->value;
    next.installed = plan.image;
    next.candidate_ready = false;
    SetPreferences(std::move(next));
    if (!WriteInstalled(options.profile, plan.image) || !Save()) {
      Error("Could not persist the installed release"); return;
    }
    auto state = transfer->state;
    state.phase = "activated"; state.message.clear(); SetTransfer(state);
    if (!Save()) { Error("Could not persist activation"); return; }
    status = "Release activated"; Publish();
  }
  void Complete(TransferResult result) {
    if (result.preview) {
      if (result.epoch != preview_epoch) return;
      available = result.plan.available;
      status = result.error.empty() ? "Update catalog ready" : result.error;
      Publish(); return;
    }
    if (result.epoch != transfer->state.epoch || failed) return;
    if (!result.error.empty()) { Error(result.error); return; }
    if (RejectOlderRelease(result.plan.image.release.id)) return;
    available = result.plan.available;
    if (resume_activation && result.plan.executable == options.executable) {
      resume_activation = false; Activate(result.plan); return;
    }
    auto next = preferences->value;
    // A locale download makes the resource installed without changing the
    // active language. A release remains a candidate until explicit selection.
    if (result.plan.image.release.id == next.installed.release.id &&
        result.plan.executable == options.executable) {
      next.installed = result.plan.image;
      if (preferences->desired_locale == result.intent.language)
        next.locale = result.intent.language;
      if (!WriteInstalled(options.profile, next.installed)) { Error("Could not save resource inventory"); return; }
    }
    next.candidate = result.plan; next.candidate_ready = true;
    SetPreferences(std::move(next));
    if (!Save()) { Error("Could not persist the prepared candidate"); return; }
    status = "Download ready"; Publish();
    // First bootstrap loads R0 without requiring an apply button before there
    // is any supplied UI content. Existing profiles always select explicitly.
    if (!ViewReady() && result.plan.executable == options.executable &&
        result.plan.image.release.id == preferences->value.installed.release.id)
      Activate(result.plan);
  }
  bool ViewReady() { std::lock_guard guard{view_mutex}; return view.ready; }
  void Initialize() {
    EnsureEditorReleaseRegistration(); EnsureClientLocalStateRegistration();
    std::error_code error; std::filesystem::create_directories(options.profile, error);
    if (error) { Error("Could not create update profile"); return; }
    lock = std::make_unique<FileLock>(options.profile / "editor-update.lock");
    if (!lock->acquired() || !BindApplication(options.profile, "shared-editor")) {
      Error("Update profile is already open or belongs to another application"); return;
    }
    if (!LoadUserStorageFile(preferences_store, options.profile) ||
        !LoadUserStorageFile(transfer_store, options.profile / "local")) {
      Error("Could not open native update state"); return;
    }
    preferences_domain = std::make_unique<ae::Domain>(preferences_store);
    transfer_domain = std::make_unique<ae::Domain>(transfer_store);
    if (preferences_store.state.contains(kPreferences)) {
      preferences = PreferencesNode::ptr::Declare(ae::CreateWith{*preferences_domain}.with_id(kPreferences));
      auto loaded = preferences.Load();
      if (!loaded) { Error("Could not load update preferences"); return; }
    } else {
      if (!preferences_store.state.empty()) { Error("Update profile has a different native schema"); return; }
      preferences = PreferencesNode::ptr::Create(ae::CreateWith{*preferences_domain}.with_id(kPreferences));
      InstalledImage installed;
      if (!ReadInstalled(options.profile, installed)) {
        if (std::filesystem::exists(options.profile / "local" / "installed.bin")) {
          Error("Could not read the installed inventory"); return;
        }
        installed = {InitialRelease(), {{"en", 0}}};
      }
      preferences->value = {std::move(installed), "en", {}, false};
      preferences->desired_locale = "en";
      InitializeRuntimeNode(*preferences);
    }
    if (transfer_store.state.contains(kTransfer)) {
      transfer = TransferNode::ptr::Declare(ae::CreateWith{*transfer_domain}.with_id(kTransfer));
      auto loaded = transfer.Load();
      if (!loaded) { Error("Could not load download state"); return; }
    } else {
      if (!transfer_store.state.empty()) { Error("Download profile has a different native schema"); return; }
      transfer = TransferNode::ptr::Create(ae::CreateWith{*transfer_domain}.with_id(kTransfer));
      transfer->state = {0, {preferences->value.installed.release.id, preferences->value.locale}, "idle", "", {}, {}};
      InitializeRuntimeNode(*transfer);
    }
    preferences->SetImmediateEventCompaction(true); transfer->SetImmediateEventCompaction(true);
    if (preferences->desired_locale.empty()) SetDesired(preferences->value.locale);
    if (!Save()) { Error("Could not initialize update state"); return; }
    if (kNativeBitmapPreparation && HasCachedComponent(Cache(options.profile), preferences->value.installed.release.supply) &&
        !PrepareBitmapCache(options.profile, preferences->value.installed,
            ExecutableDirectory() / BitmapHelperName("shared_editor"))) {
      Error("Could not prepare the installed editor bitmap cache"); return;
    }
    auto complete = [this](TransferResult result) { Post([this, result = std::move(result)]() mutable { Complete(std::move(result)); }); };
    worker = std::make_unique<TransferWorker>(options.profile, options.local_store, options.provider_uid,
        "shared-editor", [this](DownloadSnapshot state) { return Report(std::move(state)); }, complete, false, options.installation, false, "shared_editor", kNativeBitmapPreparation, options.registration_parent_uid);
    preview = std::make_unique<TransferWorker>(options.profile, options.local_store, options.provider_uid,
        "shared-editor", TransferWorker::Report{}, complete, true, options.installation, false, "shared_editor", kNativeBitmapPreparation, options.registration_parent_uid);
    Publish();
    auto const phase = transfer->state.phase;
    if (phase == "staged") {
      resume_activation = true;
      Request(transfer->state.intent, true);
    } else if (preferences->desired_locale != preferences->value.locale && phase != "paused") {
      auto desired = preferences->desired_locale;
      auto resource = FindLanguage(preferences->value.installed.release, desired);
      if (resource && (resource->full.empty() || preferences->value.installed.resources.contains(desired))) {
        auto next = preferences->value; next.locale = desired; SetPreferences(std::move(next));
        if (!Save()) { Error("Could not restore the desired locale"); return; }
        Publish();
      } else if (resource) {
        bool const prepared = phase == "ready" && transfer->state.intent.language == desired;
        Request({preferences->value.installed.release.id, desired, InstallMode::DataOnly}, prepared);
      }
    } else if (phase == "queued" || phase == "catalog" || phase == "progress") {
      Request(transfer->state.intent);
    } else if (!ViewReady() && phase != "paused") {
      Request({preferences->value.installed.release.id, preferences->value.locale});
    }
    Refresh();
  }
  void Run() {
    Initialize();
    while (!closing.load()) {
      std::deque<std::function<void()>> pending;
      {
        std::unique_lock guard{commands_mutex};
        command_ready.wait(guard, [this] { return closing.load() || !commands.empty(); });
        pending.swap(commands);
      }
      for (auto& command : pending) command();
    }
    if (preview) preview->Stop();
    if (worker) worker->Stop();
    if (preferences.is_valid() && transfer.is_valid()) (void)Save();
    preview.reset(); worker.reset();
    preferences.Reset(); transfer.Reset();
    preferences_domain.reset(); transfer_domain.reset(); lock.reset();
  }
};

EditorUpdateSession::EditorUpdateSession(EditorUpdateOptions options, Changed changed)
    : impl_{std::make_unique<Impl>(std::move(options), std::move(changed))} {}
EditorUpdateSession::~EditorUpdateSession() { Stop(); }
void EditorUpdateSession::Start() {
  if (!impl_->thread.joinable()) {
    impl_->closing.store(false);
    impl_->failed = impl_->restart = impl_->resume_activation = false;
    impl_->thread = std::thread{[this] { impl_->Run(); }};
  }
}
void EditorUpdateSession::Stop() {
  impl_->closing.store(true); impl_->command_ready.notify_one();
  if (impl_->thread.joinable()) impl_->thread.join();
}
EditorUpdateView EditorUpdateSession::View() const { std::lock_guard guard{impl_->view_mutex}; return impl_->view; }
void EditorUpdateSession::RefreshCatalog() { impl_->Post([this] { impl_->Refresh(); }); }
void EditorUpdateSession::DownloadLocale(std::string locale) {
  impl_->Post([this, locale = std::move(locale)] {
    if (!impl_->preferences.is_valid() || !FindLanguage(impl_->preferences->value.installed.release, locale)) return;
    impl_->SetDesired(impl_->preferences->value.locale);
    if (!impl_->Save()) { impl_->Error("Could not save prefetch intent"); return; }
    impl_->Request({impl_->preferences->value.installed.release.id, locale, update_lab::InstallMode::DataOnly});
  });
}
void EditorUpdateSession::SelectLocale(std::string locale) {
  ChooseLocale(std::move(locale));
}
void EditorUpdateSession::ChooseLocale(std::string locale) {
  impl_->Post([this, locale = std::move(locale)] {
    if (!impl_->preferences.is_valid() || impl_->failed || impl_->restart) return;
    auto next = impl_->preferences->value;
    auto part = FindLanguage(next.installed.release, locale);
    if (!part) return;
    impl_->SetDesired(locale);
    if (!impl_->Save()) { impl_->Error("Could not save desired locale"); return; }
    if (!part->full.empty() && !next.installed.resources.contains(locale)) {
      impl_->Request({next.installed.release.id, locale, update_lab::InstallMode::DataOnly});
      return;
    }
    next.locale = locale; impl_->SetPreferences(std::move(next));
    auto state = impl_->transfer->state;
    if ((state.phase == "queued" || state.phase == "catalog" || state.phase == "progress" || state.phase == "paused") &&
        state.intent.release == impl_->preferences->value.installed.release.id &&
        state.intent.language != locale) {
      impl_->worker->Cancel(++state.epoch); state.phase = "idle"; state.message.clear();
      impl_->SetTransfer(std::move(state));
    }
    if (!impl_->Save()) impl_->Error("Could not save locale selection"); else impl_->Publish();
  });
}
void EditorUpdateSession::DownloadRelease(unsigned release) {
  impl_->Post([this, release] { if (impl_->preferences.is_valid()) impl_->Request({release, impl_->preferences->value.locale}); });
}
void EditorUpdateSession::SelectCandidate() {
  impl_->Post([this] {
    auto const& next = impl_->preferences->value;
    if (next.candidate_ready && next.candidate.executable == impl_->options.executable) impl_->Activate(next.candidate);
  });
}
void EditorUpdateSession::Pause() {
  impl_->Post([this] {
    auto state = impl_->transfer->state;
    if (state.phase != "queued" && state.phase != "catalog" && state.phase != "progress") return;
    impl_->worker->Cancel(++state.epoch); state.phase = "paused"; impl_->SetTransfer(std::move(state));
    if (!impl_->Save()) impl_->Error("Could not pause the download"); else impl_->Publish();
  });
}
void EditorUpdateSession::Resume() {
  impl_->Post([this] { if (impl_->transfer->state.phase == "paused") impl_->Request(impl_->transfer->state.intent); });
}
void EditorUpdateSession::RestartApply() {
  impl_->Post([this] {
    auto const& next = impl_->preferences->value;
    if (!next.candidate_ready || next.candidate.executable == impl_->options.executable ||
        impl_->RejectOlderRelease(next.candidate.image.release.id)) return;
    update_lab::Bytes binary;
    if (impl_->options.installation.empty() ||
        !update_lab::ReadFile(update_lab::Cache(impl_->options.profile) / update_lab::FileId(next.candidate.executable_id), binary) ||
        !update_lab::StageExecutable(impl_->options.installation, impl_->options.profile, binary, next.candidate.executable, "shared_editor")) {
      impl_->status = "Start with the native launcher to replace the executable"; impl_->Publish(); return;
    }
    auto state = impl_->transfer->state; state.phase = "staged"; impl_->SetTransfer(std::move(state));
    if (!impl_->Save()) { impl_->Error("Could not persist the staged update"); return; }
    impl_->restart = true; impl_->status = "Restart required"; impl_->Publish();
  });
}
}
