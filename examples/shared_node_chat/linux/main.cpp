#include <gio/gio.h>
#include <gtk/gtk.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/linux/linux_presentation_host.h"
#include "apptraverse/platform/linux/linux_ui_registration.h"
#include "chat_linux_accessibility.h"
#include "chat_linux_transcript_scroll.h"
#include "chat_linux_ui_factories.h"
#include "chat_linux_window_mode.h"
#include "chat_ui_session.h"

namespace gui = apptraverse::chat::gui;
namespace {
apptraverse::ui::UiLanguage SystemLanguage() {
  std::string_view const locale{g_get_language_names()[0]};
  return locale.substr(0, locale.find_first_of("_.-@")) == "ru"
             ? apptraverse::ui::UiLanguage::kRussian
             : apptraverse::ui::UiLanguage::kEnglish;
}

std::filesystem::path DefaultProfile(bool host) {
  return std::filesystem::path{g_get_user_data_dir()} /
         "AppTraverse" / "SharedNodeChat" / "s0" / (host ? "host" : "client");
}

void NotifyNewMessage(gui::ChatUi const& model) {
  auto const title = model.Text(gui::Label::Title);
  auto const russian = model.presenter->locale->language_index() ==
                       static_cast<int>(apptraverse::ui::UiLanguage::kRussian);
  auto* payload = g_variant_ref_sink(g_variant_new(
      "(susss@as@a{sv}i)", title.c_str(), 0u, "", title.c_str(),
      russian ? "Новое сообщение" : "New message",
      g_variant_new_strv(nullptr, 0),
      g_variant_new_array(G_VARIANT_TYPE("{sv}"), nullptr, 0), -1));

  // The Freedesktop notification service is shared by GNOME, KDE and other
  // desktops. Resolve the session bus asynchronously so UI publication stays
  // responsive even when no notification daemon is running.
  g_bus_get(
      G_BUS_TYPE_SESSION, nullptr,
      [](GObject*, GAsyncResult* result, gpointer data) {
        std::unique_ptr<GVariant, decltype(&g_variant_unref)> parameters{
            static_cast<GVariant*>(data), &g_variant_unref};
        GError* error = nullptr;
        auto* bus = g_bus_get_finish(result, &error);
        if (!bus) {
          if (error) g_error_free(error);
          return;
        }
        g_dbus_connection_call(
            bus, "org.freedesktop.Notifications",
            "/org/freedesktop/Notifications", "org.freedesktop.Notifications",
            "Notify", parameters.get(),
            G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 3000, nullptr,
            nullptr, nullptr);
        g_object_unref(bus);
      },
      payload);
}
struct Application final {
  apptraverse::ui::linux::LinuxPresentationHost host{};
  std::unique_ptr<gui::Session> session;
  gui::LinuxTranscriptScroll transcript;
  gui::LinuxWindowMode window_mode;
  std::atomic<bool> closing{false}, queued{false};
  std::uint64_t copied{};
  std::unordered_set<std::string> seen_message_ids;
  bool initialized{};
  void Publish() {
    if (closing || queued.exchange(true)) return;
    g_idle_add_full(
        G_PRIORITY_DEFAULT,
        [](gpointer p) -> gboolean {
          auto& app = *static_cast<Application*>(p);
          app.queued = false;
          if (app.closing) return G_SOURCE_REMOVE;
          if (!app.transcript.Apply(*app.session, app.host)) return G_SOURCE_REMOVE;
          auto* model = app.session->Mirror();
          app.window_mode.Apply(*app.session);
          gui::ApplyLinuxAccessibility(*model);
          if (model->copy_request != app.copied) {
            app.copied = model->copy_request;
            gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD),
                                   model->connection.uid.c_str(), -1);
            app.session->Proxy().Invoke(gui::RootId(),
                                        &gui::ChatUi::ClipboardResult, true);
          }
          app.NotifyForNewMessages(*model);
          return G_SOURCE_REMOVE;
        },
        this, nullptr);
  }
  void NotifyForNewMessages(gui::ChatUi const& model) {
    std::unordered_set<std::string_view> newly_published;
    for (auto const& id : model.message_ids) {
      if (id.empty()) continue;
      auto const inserted = seen_message_ids.insert(id).second;
      if (initialized && inserted) newly_published.insert(id);
    }
    initialized = true;
    if (newly_published.empty() || model.connection.uid.empty()) return;

    auto* windows = gtk_window_list_toplevels();
    bool active = false;
    for (auto* i = windows; i; i = i->next)
      active = active || gtk_window_is_active(GTK_WINDOW(i->data));
    g_list_free(windows);
    if (active) return;

    // The transport view can be ahead of the mirror. Use it for the author
    // metadata of messages already published to GTK.
    auto const view = session->TransportView();
    if (view.local_uid != model.connection.uid) return;
    if (std::any_of(view.message_records.begin(), view.message_records.end(),
                    [&](auto const& message) {
                      return newly_published.contains(message.id) &&
                             !message.author_uid.empty() &&
                             message.author_uid != view.local_uid;
                    }))
      NotifyNewMessage(model);
  }
};
}  // namespace
int main(int argc, char** argv) {
  std::filesystem::path profile;
  std::string name = "Host", invite;
  bool host = true, load_only = false;
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--profile" && i + 1 < argc)
      profile = argv[++i];
    else if (arg == "--name" && i + 1 < argc)
      name = argv[++i];
    else if (arg == "--host")
      host = true;
    else if (arg == "--load-only")
      load_only = true;
    else if (arg == "--client") {
      host = false;
      if (i + 1 < argc && std::string(argv[i + 1]).find("--") != 0)
        invite = argv[++i];
    } else {
      g_printerr("Invalid SharedNode Chat argument: %s\n", arg.c_str());
      return 2;
    }
  }
  if (!gtk_init_check(nullptr, nullptr)) {
    g_printerr("SharedNode Chat could not open the GTK display.\n");
    return 1;
  }
  using namespace apptraverse::ui::linux;
  EnsureLinuxUiPresenterRegistration();
  gui::EnsureUiRegistration();
  auto factories = gui::ChatLinuxUiFactories();
  factories.prepare_device = [environment = ReadLinuxDeviceEnvironment()](
                                 apptraverse::ui::UiDeviceState& state) {
    state.ObserveEnvironment(
        environment, apptraverse::ui::UiEnvironmentReason::kStartup);
  };
  factories.startup_language = SystemLanguage();
  gui::ConfigureUiFactories(std::move(factories));
  std::error_code profile_error;
  if (profile.empty()) profile = DefaultProfile(host);
  std::filesystem::create_directories(profile, profile_error);
  if (profile_error) {
    g_printerr("SharedNode Chat profile '%s': %s\n", profile.c_str(),
               profile_error.message().c_str());
    return 1;
  }
  auto const lock_path = profile / ".host.lock";
  int const profile_lock = open(lock_path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
  if (profile_lock < 0 || flock(profile_lock, LOCK_EX | LOCK_NB) < 0) {
    int const lock_error = errno;
    if (profile_lock >= 0) close(profile_lock);
    g_printerr("SharedNode Chat could not lock profile '%s': %s\n",
               profile.c_str(), g_strerror(lock_error));
    return 1;
  }
  Application app;
  app.host.opaque = &app;
  app.host.on_desktop_window_user_close = [](void* p, ae::Obj*) {
    auto& app = *static_cast<Application*>(p);
    app.closing = true;
    gtk_main_quit();
  };
  app.session = std::make_unique<gui::Session>(
      profile, name, host, invite, [&] { app.Publish(); }, load_only);
  if (auto* push = std::getenv("APPTRAVERSE_PUSH_SERVICE_UID"))
    app.session->ConfigurePush(push);
  app.session->Start();
  gtk_main();
  app.closing = true;
  app.transcript.FlushObservation();
  app.session->Stop();
  while (g_source_remove_by_user_data(&app)) {
  }
  close(profile_lock);
  return 0;
}
