#include <gtk/gtk.h>
#include <atomic>
#include <cstdlib>
#include "apptraverse/desktop_profile.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/linux/linux_presentation_host.h"
#include "editor_linux_presenter.h"
#include "editor_ui_session.h"
#include "../update_lab/wire.h"
namespace gui = apptraverse::example::shared_editor::gui;
namespace {
struct Application {
  apptraverse::ui::linux::LinuxPresentationHost host;
  std::unique_ptr<gui::Session> session;
  std::atomic<bool> closing{false}, queued{false};
  std::filesystem::path health_file;
  std::string health_token;
  bool suppress_health{},health_sent{},updates_configured{};
  int exit_code{};
  std::uint64_t copied{};
  void Publish() {
    if (closing || queued.exchange(true)) return;
    g_idle_add_full(G_PRIORITY_DEFAULT, [](gpointer opaque) -> gboolean {
      auto& self = *static_cast<Application*>(opaque);
      self.queued = false;
      if (!self.closing&&self.session->ApplyPublication(&self.host)){
        auto* root=self.session->Mirror();
        if(root->copy_request!=self.copied){
          self.copied=root->copy_request;auto value=self.session->PrivateInvitation();bool copied=!value.empty();
          if(copied)gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD),value.c_str(),-1);
          self.session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::ClipboardResult,copied);
        }
        if(!self.suppress_health&&!self.health_sent&&!self.health_file.empty()&&(!self.updates_configured||root->update.ready)){
          self.health_sent=update_lab::AtomicWrite(self.health_file,update_lab::Bytes{self.health_token.begin(),self.health_token.end()});
          if(!self.health_sent){self.exit_code=1;self.closing=true;gtk_main_quit();}
        }
        if(root->update.restart_required){self.exit_code=42;self.closing=true;gtk_main_quit();}
      }
      return G_SOURCE_REMOVE;
    }, this, nullptr);
  }
};
}
int main(int argc, char** argv) {
  std::filesystem::path profile, installation, store, health_file, google_python, google_helper;
  std::string name = "Host", invite, accounts, mailbox,provider,health_token;
  bool host = true,suppress_health=false;
  for (int i = 1; i < argc; ++i) {
    std::string argument = argv[i];
    if (argument == "--host") host = true;
    else if (argument == "--client") {
      host = false; if (name == "Host") name = "Editor";
      if (i + 1 < argc && std::string{argv[i + 1]}.find("--") != 0) invite = argv[++i];
    } else if (argument == "--profile" && i + 1 < argc) profile = argv[++i];
    else if (argument == "--accounts-service" && i + 1 < argc) accounts = argv[++i];
    else if (argument == "--mailbox-service" && i + 1 < argc) mailbox = argv[++i];
    else if(argument=="--google-python"&&i+1<argc)google_python=std::filesystem::absolute(argv[++i]);
    else if(argument=="--google-helper"&&i+1<argc)google_helper=std::filesystem::absolute(argv[++i]);
    else if (argument == "--install" && i + 1 < argc) installation = argv[++i];
    else if ((argument == "--store"||argument=="--update-store") && i + 1 < argc) store = argv[++i];
    else if ((argument == "--provider"||argument=="--update-provider") && i + 1 < argc) provider = argv[++i];
    else if (argument == "--health-file" && i + 1 < argc) health_file = argv[++i];
    else if (argument == "--health-token" && i + 1 < argc) health_token = argv[++i];
    else if (argument == "--app" && i + 1 < argc) {if(std::string{argv[++i]}!="shared-editor")return 1;}
    else if (argument == "--suppress-health") suppress_health=true;
    else if (argument == "--no-action") {}
    else if (argument == "--name" && i + 1 < argc) name = argv[++i];
    else return 1;
  }
  if (!gtk_init_check(nullptr, nullptr)) return 1;
  if (profile.empty()) {
    auto base = apptraverse::DesktopProfileDirectory("SharedNodeEditor", apptraverse::DesktopProfileKind::User);
    if (!base) {
      apptraverse::WriteFatalStderr("Could not resolve the SharedEditor profile directory\n");
      return 1;
    }
    profile = *base / (host ? "host" : "client");
  }
  std::error_code profile_error;
  profile = std::filesystem::absolute(profile, profile_error).lexically_normal();
  if (profile_error) {
    apptraverse::WriteFatalStderr("Could not resolve the SharedEditor profile path\n");
    return 1;
  }
  update_lab::FileLock profile_lease{profile / "editor-ui.lock"};
  if (!profile_lease.acquired()) {
    apptraverse::WriteFatalStderr("Could not acquire the SharedEditor UI profile lease\n");
    return 1;
  }
  gui::EnsureUiRegistration();gui::ConfigureLinuxUi();
  Application application;
  application.health_file=health_file;application.health_token=health_token;application.suppress_health=suppress_health;
  application.updates_configured=!installation.empty()||!store.empty()||!provider.empty();
  application.host.opaque = &application;
  application.host.on_desktop_window_user_close = [](void* value, ae::Obj*) {
    static_cast<Application*>(value)->closing = true; gtk_main_quit();
  };
  application.session = std::make_unique<gui::Session>(profile, name, host, invite, [&] { application.Publish(); });
  application.session->SetExecutableRevision(APPTRAVERSE_EDITOR_EXECUTABLE_VERSION);
  if(!google_python.empty()||!google_helper.empty())application.session->ConfigureGoogle({{},google_python,google_helper});
  if(accounts.empty())if(auto value=std::getenv("APPTRAVERSE_EDITOR_ACCOUNTS_UID"))accounts=value;
  if(mailbox.empty())if(auto value=std::getenv("APPTRAVERSE_EDITOR_MAILBOX_UID"))mailbox=value;
  if(!accounts.empty())application.session->ConfigureAccounts(accounts);
  if(!mailbox.empty())application.session->ConfigureMailbox(mailbox);
  if(application.updates_configured)application.session->ConfigureUpdates({profile,installation,store,provider,APPTRAVERSE_EDITOR_EXECUTABLE_VERSION});
  application.session->Start();gtk_main();
  application.closing = true;application.session->Stop();
  while (g_source_remove_by_user_data(&application)) {}
  return application.exit_code;
}
