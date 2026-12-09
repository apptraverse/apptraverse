#include <gtk/gtk.h>
#include <atomic>
#include <cstdlib>
#include "apptraverse/platform/linux/linux_presentation_host.h"
#include "editor_linux_presenter.h"
#include "editor_ui_session.h"
namespace gui = apptraverse::example::shared_editor::gui;
namespace {
struct Application {
  apptraverse::ui::linux::LinuxPresentationHost host;
  std::unique_ptr<gui::Session> session;
  std::atomic<bool> closing{false}, queued{false};
  void Publish() {
    if (closing || queued.exchange(true)) return;
    g_idle_add_full(G_PRIORITY_DEFAULT, [](gpointer opaque) -> gboolean {
      auto& self = *static_cast<Application*>(opaque);
      self.queued = false;
      if (!self.closing) self.session->ApplyPublication(&self.host);
      return G_SOURCE_REMOVE;
    }, this, nullptr);
  }
};
}
int main(int argc, char** argv) {
  std::filesystem::path profile = "shared-editor-host", supply;
  std::string name = "Host", invite, accounts, mailbox;
  bool host = true;
  for (int i = 1; i < argc; ++i) {
    std::string argument = argv[i];
    if (argument == "--host") host = true;
    else if (argument == "--client") {
      host = false; if (name == "Host") name = "Editor";
      if (i + 1 < argc && std::string{argv[i + 1]}.find("--") != 0) invite = argv[++i];
    } else if (argument == "--profile" && i + 1 < argc) profile = argv[++i];
    else if (argument == "--accounts-service" && i + 1 < argc) accounts = argv[++i];
    else if (argument == "--mailbox-service" && i + 1 < argc) mailbox = argv[++i];
    else if (argument == "--name" && i + 1 < argc) name = argv[++i];
    else if (argument == "--distill-only" && i + 1 < argc) supply = argv[++i];
    else return 1;
  }
  if (!gtk_init_check(nullptr, nullptr)) return 1;
  gui::EnsureUiRegistration();gui::ConfigureLinuxUi();
#ifdef APPTRAVERSE_EDITOR_UI_PRODUCER
  if (!supply.empty()) return gui::ExportUiSupply(supply);
#else
  if (!supply.empty()) return 1;
#endif
  Application application;
  application.host.opaque = &application;
  application.host.on_desktop_window_user_close = [](void* value, ae::Obj*) {
    static_cast<Application*>(value)->closing = true; gtk_main_quit();
  };
  application.session = std::make_unique<gui::Session>(profile, name, host, invite, [&] { application.Publish(); });
  if(accounts.empty())if(auto value=std::getenv("APPTRAVERSE_EDITOR_ACCOUNTS_UID"))accounts=value;
  if(mailbox.empty())if(auto value=std::getenv("APPTRAVERSE_EDITOR_MAILBOX_UID"))mailbox=value;
  if(!accounts.empty())application.session->ConfigureAccounts(accounts);
  if(!mailbox.empty())application.session->ConfigureMailbox(mailbox);
  application.session->Start();gtk_main();
  application.closing = true;application.session->Stop();
  while (g_source_remove_by_user_data(&application)) {}
  return 0;
}
