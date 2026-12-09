#include "editor_ui_session.h"
#include <atomic>
#include <cstdlib>
#include <thread>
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
struct Session::Impl {
  Impl(std::filesystem::path profile, std::string name, bool is_host,
       std::string invited, std::function<void()> callback,
       EditorSession::PrepareProfile prepare, EditorSession::FlushProfile flush,
       EditorSession::AdaptersFactory adapters)
      : host{is_host}, invite{std::move(invited)}, display_name{name},
        ui_profile{profile / "ui"}, changed{std::move(callback)},
        proxy{[this](auto work) { runtime.Post(std::move(work)); }},
        editor{std::move(profile), std::move(name), [this] { Changed(); },
               std::move(prepare), std::move(flush), adapters ? std::move(adapters)
                 : EditorSession::AdaptersFactory{[](auto const& path) {
                     return MakeAetherConnectionAdapters(path, "shared-node-editor");
                   }}} {}
  bool host{}, started{}, initial_action{};
  std::string invite, display_name;
  std::filesystem::path ui_profile;
  std::function<void()> changed;
  std::atomic<bool> stopping{false};
  ApplicationModelRuntime runtime{PublicationObjectSource::CanonicalGraph};
  ModelObjectProxy proxy;
  EditorSession editor;
  std::thread worker;
  std::unique_ptr<ApplicationUiSession> ui;
  std::function<void(std::vector<std::uint8_t> const&)> capture;
  std::function<void(std::vector<std::uint8_t>&)> fault;
  ae::RamDomainStorage* active_local{};
  std::set<ae::ObjId> local_roots;
  bool Persist(EditorUi& root) {
    ae::DomainGraph graph{root.domain, ae::GraphSerializationScope::LocalPersistent};
    for (auto id : local_roots) {
      auto object = root.domain->Find(id);
      if (!object || !graph.SaveRoot(object, id).IsOk()) return false;
    }
    return SaveUserStorageFile(*active_local, ui_profile / "local");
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
      root.EditInvite(invite);
      root.Accept(editor.View());
      root.SyncAccountLayout();
    };
    hooks.persist = [this](EditorUi& root) { return Persist(root) ? 0 : 1; };
    // UI-local presentation state is an ordinary independent RAM partition.
    int result = RunClientLocalApplicationModelSession(user, local, backing,
        constants, RootId(), runtime,
        [this](auto) { if (!stopping.load()) changed(); }, hooks);
    if (result != 0) std::abort();
    active_local = nullptr;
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
void Session::ConfigureMailbox(std::string service_uid) { impl_->editor.ConfigureMailbox(std::move(service_uid)); }
void Session::ConfigureAccounts(std::string service_uid) { impl_->editor.ConfigureAccounts(std::move(service_uid)); }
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
  impl_->editor.Start();
}
void Session::Stop() {
  if (impl_->stopping.exchange(true) || !impl_->started) return;
  impl_->runtime.SyncPost([](ae::Domain&) {});
  impl_->editor.Stop();
  impl_->runtime.AbandonUnconsumedPublicationsForTeardown();
  impl_->worker.join();
  impl_->ui.reset();
}
bool Session::ApplyPublication(void* host) {
  if (impl_->stopping.load()) return false;
  auto bytes = impl_->runtime.TakePublishedCopyForUiApply();
  if (bytes.empty()) return false;
  if (impl_->capture) impl_->capture(bytes);
  if (impl_->fault) impl_->fault(bytes);
  if (!impl_->ui) impl_->ui = std::make_unique<ApplicationUiSession>(bytes, host, impl_->proxy);
  else impl_->ui->ApplyStructural(bytes);
  impl_->runtime.NotifyPublicationConsumed();
  return true;
}
EditorUi const* Session::Mirror() const {
  return impl_->ui ? &static_cast<EditorUi const&>(impl_->ui->root()) : nullptr;
}
ModelObjectProxy& Session::Proxy() { return impl_->proxy; }
}
