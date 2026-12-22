#include <gtk/gtk.h>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <thread>
#include "apptraverse/platform/linux/linux_presentation_host.h"
#include "apptraverse/platform/linux/linux_ui_list_presenter.h"
#include "apptraverse/platform/linux/linux_ui_push_button_presenter.h"
#include "apptraverse/platform/linux/linux_ui_registration.h"
#include "apptraverse/platform/linux/linux_ui_text_control_presenter.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"
#include "chat_controls.h"
#include "chat_memory_transport.h"
#include "chat_ui_session.h"
#include "linux/chat_linux_accessibility.h"
#include "linux/chat_linux_transcript_scroll.h"
#include "linux/chat_linux_window_mode.h"
#include <gdk/gdkx.h>
using namespace apptraverse;
using namespace apptraverse::ui::linux;
namespace gui = apptraverse::chat::gui;
using namespace std::chrono_literals;
#define CHECK(x)                                            \
  do {                                                      \
    if (!(x)) {                                             \
      std::cerr << "FAIL " #x " line " << __LINE__ << '\n'; \
      std::abort();                                         \
    }                                                       \
  } while (false)
namespace {
constexpr auto kHostId = "10000000-0000-4000-8000-000000000001";
constexpr auto kClientId = "10000000-0000-4000-8000-000000000002";
struct Fixture {
  char const* stage = "startup";
  LinuxPresentationHost host;
  gui::Session session;
  gui::LinuxTranscriptScroll transcript;
  gui::LinuxWindowMode window_mode;
  Fixture(std::filesystem::path path, chat::test::Hub& hub, bool is_host = true)
      : session{std::move(path), is_host ? "LinuxNativeTest" : "LinuxPeer",
                is_host, "", [] {}, true, {}, {},
                chat::test::Adapters(hub, is_host ? kHostId : kClientId)} {}
  void Pump() {
    // A continuously rescheduled native frame must not hide test deadlines.
    for (int i = 0; i < 64 && gtk_events_pending(); ++i)
      gtk_main_iteration_do(FALSE);
    if (transcript.Apply(session, host)) {
      window_mode.Apply(session);
      gui::ApplyLinuxAccessibility(*session.Mirror());
    }
  }
  template <class F>
  void Until(F ready) {
    auto limit = std::chrono::steady_clock::now() + 15s;
    while (!ready()) {
      if (std::chrono::steady_clock::now() >= limit) {
        auto v = session.TransportView();
        std::cerr << "stage=" << stage << " ready=" << v.ready
                  << " room=" << v.in_room << " status=" << v.status
                  << " draft="
                  << (session.Mirror() ? session.Mirror()->editing.draft
                                       : std::string{})
                  << '\n';
        if (auto const* model = session.Mirror()) {
          auto* window = GTK_WINDOW(Window());
          int width{}, height{}, x{}, y{};
          gtk_window_get_size(window, &width, &height);
          gtk_window_get_position(window, &x, &y);
          std::cerr << "native maximized=" << gtk_window_is_maximized(window)
                    << " LOCAL maximized=" << model->WindowMaximized()
                    << " frame=" << x << "," << y << " " << width
                    << "x" << height << '\n';
        }
        CHECK(false);
      }
      Pump();
      std::this_thread::sleep_for(2ms);
    }
    Pump();
  }
  void PumpFor(std::chrono::milliseconds duration) {
    auto const end = std::chrono::steady_clock::now() + duration;
    do {
      Pump();
      std::this_thread::sleep_for(2ms);
    } while (std::chrono::steady_clock::now() < end);
  }
  LinuxTextControlPresenter* Text(unsigned id) {
    for (auto const& p : session.Mirror()->native.presenters)
      if (p->GetClassId() == LinuxTextControlPresenter::kClassId) {
        auto* text = static_cast<LinuxTextControlPresenter*>(p.operator->());
        if (text->control_id == id) return text;
      }
    std::abort();
  }
  LinuxPushButtonPresenter* Button(unsigned id) {
    for (auto const& p : session.Mirror()->native.presenters)
      if (p->GetClassId() == LinuxPushButtonPresenter::kClassId) {
        auto* button = static_cast<LinuxPushButtonPresenter*>(p.operator->());
        if (button->control_id == id) return button;
      }
    std::abort();
  }
  GtkWidget* Window() {
    return static_cast<LinuxDesktopWindowPresenter*>(
               session.Mirror()->presenter.operator->())->TopLevelWindow();
  }
  GtkWidget* People() {
    for (auto const& p : session.Mirror()->native.presenters)
      if (p->GetClassId() == LinuxListContainerPresenter::kClassId)
        return static_cast<LinuxListContainerPresenter&>(*p).ListWidget();
    std::abort();
  }
};
struct Point { int x; int y; };
Point Position(GtkWidget* widget, GtkWidget* window) {
  Point p{};
  CHECK(gtk_widget_translate_coordinates(widget, window, 0, 0, &p.x, &p.y));
  return p;
}
double RedForeground(GtkWidget* widget) {
  GdkRGBA color{};
  gtk_style_context_get_color(gtk_widget_get_style_context(widget),
                              GTK_STATE_FLAG_NORMAL, &color);
  return color.red;
}
GtkTextView* Transcript(Fixture& fixture) {
  return GTK_TEXT_VIEW(fixture.Text(chat::kMessagesControl)->NativeWidget());
}
GtkAdjustment* TranscriptAdjustment(Fixture& fixture) {
  return gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(Transcript(fixture)));
}
bool AtTranscriptAnchor(Fixture& fixture, gui::TranscriptAnchor const& anchor) {
  auto const& chat = *fixture.session.Mirror();
  auto const position = chat.ResolveTranscriptScroll();
  if (chat.TranscriptScroll() != anchor || !position) return false;

  auto const& rows = chat.connection.messages;
  auto offset = g_utf8_strlen(rows[position->row].data(),
                             position->text_byte_offset);
  for (std::size_t row{}; row < position->row; ++row)
    offset += g_utf8_strlen(rows[row].data(), rows[row].size()) + 1;

  auto* view = Transcript(fixture);
  GtkTextIter at{};
  gtk_text_buffer_get_iter_at_offset(gtk_text_view_get_buffer(view), &at,
                                     static_cast<int>(offset));
  GdkRectangle visible{}, location{};
  gtk_text_view_get_visible_rect(view, &visible);
  gtk_text_view_get_iter_location(view, &at, &location);
  return std::abs(visible.y - location.y) <= 2;
}
bool NativeMaximized(Fixture& fixture) {
  return gtk_window_is_maximized(GTK_WINDOW(fixture.Window()));
}

void VerifyWindow(Fixture& f, bool is_host) {
  auto const* root = f.session.Mirror();
  auto* window = f.Window();
  CHECK(GTK_IS_WINDOW(window));
  CHECK(root->native.presenters.size() == 12);
  auto* uid = f.Text(chat::kUidControl)->NativeWidget();
  auto* invite = f.Text(chat::kInviteControl)->NativeWidget();
  auto* copy = f.Button(chat::kHostControl)->ButtonWidget();
  auto* join = f.Button(chat::kJoinControl)->ButtonWidget();
  auto* input = f.Text(chat::kInputControl)->NativeWidget();
  auto* send = f.Button(chat::kSendControl)->ButtonWidget();
  auto* people_caption = f.Text(111)->NativeWidget();
  auto* messages_caption = f.Text(112)->NativeWidget();
  auto* status = f.Text(chat::kStatusControl)->NativeWidget();
  f.Until([&] {
    return gtk_widget_get_allocated_width(input) > 1 &&
           gtk_widget_get_allocated_width(messages_caption) > 1;
  });
  CHECK(bool(gtk_widget_get_visible(uid)) == is_host);
  CHECK(bool(gtk_widget_get_visible(copy)) == is_host);
  CHECK(bool(gtk_widget_get_visible(invite)) != is_host);
  CHECK(bool(gtk_widget_get_visible(join)) != is_host);
  CHECK(std::string{gtk_button_get_label(GTK_BUTTON(copy))} == "Copy");
  CHECK(std::string{gtk_button_get_label(GTK_BUTTON(join))} == "Join");
  CHECK(std::string{gtk_button_get_label(GTK_BUTTON(send))} == "Send");
  CHECK(std::string{gtk_label_get_text(GTK_LABEL(people_caption))} == "Participants");
  CHECK(std::string{gtk_label_get_text(GTK_LABEL(messages_caption))} == "Messages");
  CHECK(std::string{atk_object_get_name(gtk_widget_get_accessible(f.People()))}
        == "Participants");
  auto const top = Position(is_host ? uid : invite, window);
  auto const top_button = Position(is_host ? copy : join, window);
  auto const people = Position(people_caption, window);
  auto const messages = Position(messages_caption, window);
  auto const editor = Position(input, window);
  auto const send_button = Position(send, window);
  CHECK(top.x < top_button.x && top.y < people.y);
  CHECK(people.x < messages.x && messages.y < editor.y);
  CHECK(editor.x < send_button.x && editor.y < Position(status, window).y);
  std::cout << "GTK " << (is_host ? "host" : "client") << " window: "
            << (is_host ? "ID and Copy" : "invite and Join")
            << " at y=" << top.y << ", "
            << gtk_label_get_text(GTK_LABEL(people_caption)) << " at x=" << people.x
            << ", " << gtk_label_get_text(GTK_LABEL(messages_caption))
            << " at x=" << messages.x << ", editor and "
            << gtk_button_get_label(GTK_BUTTON(send)) << " at y=" << editor.y
            << ", status at y=" << Position(status, window).y << '\n';
}
}  // namespace
int main(int argc, char** argv) {
  bool const checkpoint = argc == 3 && std::string_view{argv[2]} == "--checkpoint";
  CHECK((argc == 2 || checkpoint) && !std::filesystem::exists(argv[1]));
  auto const environment = "APPTRAVERSE_SHARED_NODE_CHECKPOINT_INTERVAL_MS";
  CHECK((checkpoint ? unsetenv(environment) : setenv(environment, "disabled", 1)) == 0);
  CHECK(gtk_init_check(nullptr, nullptr));
  bool const x11 = GDK_IS_X11_DISPLAY(gdk_display_get_default());
  g_object_set(gtk_settings_get_default(), "gtk-theme-name", "Adwaita",
               "gtk-application-prefer-dark-theme", FALSE, nullptr);
  EnsureLinuxUiPresenterRegistration();
  gui::EnsureUiRegistration();
  auto env = ReadLinuxDeviceEnvironment();
  gui::ConfigureUiFactories(
      {[](ae::Domain& d) {
         return LinuxDesktopWindowPresenter::ptr::Create(ae::CreateWith{d});
       },
       [](ae::Domain& d) {
         return LinuxPushButtonPresenter::ptr::Create(ae::CreateWith{d});
       },
       [](ae::Domain& d) {
         return LinuxTextControlPresenter::ptr::Create(ae::CreateWith{d});
       },
       [](ae::Domain& d) {
         return LinuxListContainerPresenter::ptr::Create(ae::CreateWith{d});
       },
       [env](ui::UiDeviceState& s) {
         s.ObserveEnvironment(env, ui::UiEnvironmentReason::kStartup);
       }});
  chat::test::Hub hub;
  auto const profiles = std::filesystem::path{argv[1]};
  int saved_width{}, saved_height{}, saved_x{}, saved_y{};
  {
    Fixture f{profiles / "host", hub};
    Fixture peer{profiles / "client", hub, false};
    f.session.Start();
    f.Until([&] {
      auto* m = f.session.Mirror();
      return m && m->connection.in_room;
    });
    peer.session.Start();
    peer.Until([&] {
      auto const* model = peer.session.Mirror();
      return model && model->connection.ready && gtk_widget_get_mapped(peer.Window());
    });
    f.Pump();
    VerifyWindow(f, true);
    VerifyWindow(peer, false);
    CHECK(!gtk_widget_get_sensitive(peer.Button(chat::kSendControl)->ButtonWidget()));
    auto const copy_request = f.session.Mirror()->copy_request;
    gtk_button_clicked(GTK_BUTTON(f.Button(chat::kHostControl)->ButtonWidget()));
    f.Until([&] { return f.session.Mirror()->copy_request == copy_request + 1; });
    gtk_entry_set_text(GTK_ENTRY(peer.Text(chat::kInviteControl)->NativeWidget()), kHostId);
    peer.Until([&] { return peer.session.Mirror()->editing.invite == kHostId; });
    gtk_button_clicked(GTK_BUTTON(peer.Button(chat::kJoinControl)->ButtonWidget()));
    f.Until([&] {
      peer.Pump();
      return peer.session.Mirror()->connection.in_room &&
             f.session.Mirror()->connection.people.size() == 2;
    });
    CHECK(gtk_widget_get_sensitive(peer.Button(chat::kSendControl)->ButtonWidget()));
    CHECK(!gtk_widget_get_sensitive(peer.Button(chat::kJoinControl)->ButtonWidget()));
    CHECK(!gtk_editable_get_editable(
        GTK_EDITABLE(peer.Text(chat::kInviteControl)->NativeWidget())));
    CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(f.People()), 1));
    f.stage = "typing";
    auto* input = f.Text(chat::kInputControl)->NativeWidget();
    auto* uid = f.Text(chat::kUidControl)->NativeWidget();
    auto* history = f.Text(chat::kMessagesControl)->NativeWidget();
    CHECK(GTK_IS_ENTRY(input) && GTK_IS_TEXT_VIEW(history));
    CHECK(std::string{atk_object_get_name(gtk_widget_get_accessible(input))} ==
          "Message");
    CHECK(!gtk_editable_get_editable(GTK_EDITABLE(uid)) &&
          !gtk_text_view_get_editable(GTK_TEXT_VIEW(history)));
    if (x11)
      CHECK(std::system("xdotool search --name '^SharedNode Chat - "
                        "LinuxNativeTest$' windowactivate --sync") == 0);
    gtk_widget_grab_focus(input);
    f.Pump();
    if (x11)
      CHECK(std::system("xdotool type --clearmodifiers --delay 0 rapid-native") == 0);
    else
      gtk_entry_set_text(GTK_ENTRY(input), "rapid-native");
    f.Until(
        [&] { return f.session.Mirror()->editing.draft == "rapid-native"; });
    CHECK(gtk_window_get_focus(GTK_WINDOW(f.Window())) == input);
    gtk_editable_set_position(GTK_EDITABLE(input), 4);
    auto const light_foreground = RedForeground(input);
    auto* live_window = f.Window();
    auto device = f.session.Mirror()->device_state.id();
    f.session.Proxy().Invoke(
        device, &ui::UiDeviceState::SetAppearance,
        ui::UiAppearancePreferences{ui::UiThemeMode::kDark, true});
    f.Until([&] {
      return f.session.Mirror()->device_state->appearance.theme ==
                 ui::UiThemeMode::kDark &&
             RedForeground(f.Text(chat::kInputControl)->NativeWidget()) >
                 light_foreground;
    });
    CHECK(f.Window() == live_window && f.Text(chat::kInputControl)->NativeWidget() == input);
    CHECK(gtk_window_get_focus(GTK_WINDOW(f.Window())) == input &&
          gtk_editable_get_position(GTK_EDITABLE(input)) == 4);
    CHECK(std::string{gtk_entry_get_text(GTK_ENTRY(input))} == "rapid-native");
    g_object_set(gtk_settings_get_default(), "gtk-theme-name", "HighContrast",
                 "gtk-xft-dpi", 144 * 1024, nullptr);
    f.Until([&] {
      auto const& environment = f.session.Mirror()->device_state->environment;
      return environment.high_contrast && environment.text_scale_milli == 1500;
    });
    g_object_set(gtk_settings_get_default(), "gtk-theme-name", "Adwaita",
                 "gtk-xft-dpi", 96 * 1024, nullptr);
    f.Until([&] {
      auto const& environment = f.session.Mirror()->device_state->environment;
      return !environment.high_contrast && environment.text_scale_milli == 1000;
    });
    f.stage = "remount";
    f.session.RemountPresentation();
    f.Pump();
    input = f.Text(chat::kInputControl)->NativeWidget();
    CHECK(std::string{gtk_entry_get_text(GTK_ENTRY(input))} == "rapid-native");
    if (x11)
      CHECK(std::system("xdotool search --name '^SharedNode Chat - "
                        "LinuxNativeTest$' windowactivate --sync") == 0);
    gtk_widget_grab_focus(input);
    gtk_editable_set_position(GTK_EDITABLE(input), -1);
    f.Pump();
    if (x11)
      CHECK(std::system("xdotool type --clearmodifiers --delay 0 -- -remount") == 0);
    else
      gtk_entry_set_text(GTK_ENTRY(input), "rapid-native-remount");
    f.Until([&] {
      return f.session.Mirror()->editing.draft == "rapid-native-remount";
    });
    f.stage = "enter";
    if (x11)
      CHECK(std::system("xdotool key Return") == 0);
    else
      g_signal_emit_by_name(input, "activate");
    f.Until(
        [&] { return f.session.Mirror()->connection.messages.size() == 1; });
    CHECK(f.session.Mirror()->editing.draft.empty());
    gtk_entry_set_text(GTK_ENTRY(input), "button-message Hello 🌍");
    f.Until([&] {
      return f.session.Mirror()->editing.draft == "button-message Hello 🌍";
    });
    gtk_button_clicked(
        GTK_BUTTON(f.Button(chat::kSendControl)->ButtonWidget()));
    f.Until(
        [&] { return f.session.Mirror()->connection.messages.size() == 2; });
    CHECK(gtk_window_get_focus(GTK_WINDOW(f.Window())) == input);
    peer.Until([&] {
      return peer.session.Mirror()->connection.messages ==
             f.session.Mirror()->connection.messages;
    });
    CHECK(peer.session.Mirror()->connection.messages.back() ==
          "LinuxNativeTest: button-message Hello 🌍");
    gtk_entry_set_text(GTK_ENTRY(peer.Text(chat::kInputControl)->NativeWidget()),
                       "reply from GTK client");
    peer.Until([&] {
      return peer.session.Mirror()->editing.draft == "reply from GTK client";
    });
    gtk_button_clicked(GTK_BUTTON(peer.Button(chat::kSendControl)->ButtonWidget()));
    f.Until([&] {
      peer.Pump();
      auto const& messages = f.session.Mirror()->connection.messages;
      return messages.size() == 3 && messages.back() == "LinuxPeer: reply from GTK client";
    });

    if (checkpoint) {
      auto const expected = peer.session.Mirror()->connection.messages;
      peer.session.Stop();
      f.session.Stop();
      Fixture reopened{profiles / "client", hub, false};
      reopened.stage = "restore the visible GTK transcript from the local checkpoint";
      reopened.session.Start();
      reopened.Until([&] {
        auto const* model = reopened.session.Mirror();
        if (!model || !reopened.Window() || model->connection.messages != expected) return false;
        auto* buffer = gtk_text_view_get_buffer(Transcript(reopened));
        GtkTextIter first, last;
        gtk_text_buffer_get_bounds(buffer, &first, &last);
        auto* raw = gtk_text_buffer_get_text(buffer, &first, &last, false);
        std::string_view const visible{raw};
        bool const restored = visible.find("button-message") != visible.npos &&
            visible.find("reply from GTK client") != visible.npos;
        g_free(raw);
        return restored;
      });
      reopened.session.Stop();
      std::cout << "PASS GTK visible transcript restored from default checkpoint\n";
      return 0;
    }

    f.stage = "resize and idle after message publication";
    auto* window = f.Window();
    int const previous_width = gtk_widget_get_allocated_width(input);
    int width{}, height{};
    gtk_window_get_size(GTK_WINDOW(window), &width, &height);
    gtk_window_resize(GTK_WINDOW(window), width + 100, height + 40);
    f.Until([&] { return gtk_widget_get_allocated_width(input) > previous_width; });
    f.PumpFor(800ms);
    unsigned allocations{};
    auto const handler = g_signal_connect(
        window, "size-allocate",
        G_CALLBACK(+[](GtkWidget*, GtkAllocation*, gpointer data) {
          ++*static_cast<unsigned*>(data);
        }),
        &allocations);
    f.PumpFor(1000ms);
    g_signal_handler_disconnect(window, handler);
    if (allocations > 3) std::cerr << "Idle size allocations: " << allocations << '\n';
    CHECK(allocations <= 3);
    gtk_window_get_size(GTK_WINDOW(window), &saved_width, &saved_height);
    if (x11)
      gtk_window_get_position(GTK_WINDOW(window), &saved_x, &saved_y);

    f.stage = "scroll to a stable transcript message";
    auto send_from_host = [&](std::string const& text) {
      auto const prior = f.session.Mirror()->connection.messages.size();
      gtk_entry_set_text(GTK_ENTRY(input), text.c_str());
      f.Until([&] { return f.session.Mirror()->editing.draft == text; });
      gtk_button_clicked(GTK_BUTTON(f.Button(chat::kSendControl)->ButtonWidget()));
      f.Until([&] {
        peer.Pump();
        return f.session.Mirror()->connection.messages.size() == prior + 1 &&
               peer.session.Mirror()->connection.messages.size() == prior + 1;
      });
    };
    for (int i{}; i < 24; ++i) {
      send_from_host("Conversation " + std::to_string(i) +
                     " — long message that wraps when the chat window is narrow.");
    }
    auto* adjustment = TranscriptAdjustment(peer);
    auto scroll_end = [&] {
      return gtk_adjustment_get_upper(adjustment) -
             gtk_adjustment_get_page_size(adjustment);
    };
    peer.Until([&] {
      return scroll_end() > 80 &&
             std::abs(gtk_adjustment_get_value(adjustment) - scroll_end()) <= 2;
    });
    gtk_adjustment_set_value(adjustment, scroll_end() * 0.4);
    peer.Until([&] {
      return !peer.session.Mirror()->TranscriptScroll().message_id.empty();
    });
    auto const anchor = peer.session.Mirror()->TranscriptScroll();
    send_from_host("A new message while the client reads its history.");
    peer.Until([&] { return AtTranscriptAnchor(peer, anchor); });
    peer.transcript.FlushObservation();
    peer.session.Stop();

    Fixture rejoined{profiles / "client", hub, false};
    rejoined.stage = "restore LOCAL scroll after reconnect and snapshot";
    rejoined.session.Start();
    rejoined.Until([&] {
      auto const* chat = rejoined.session.Mirror();
      return chat && chat->connection.ready;
    });
    CHECK(rejoined.session.Mirror()->connection.messages.empty());
    CHECK(rejoined.session.Mirror()->TranscriptScroll() == anchor);
    gtk_entry_set_text(
        GTK_ENTRY(rejoined.Text(chat::kInviteControl)->NativeWidget()), kHostId);
    rejoined.Until([&] {
      return rejoined.session.Mirror()->editing.invite == kHostId;
    });
    gtk_button_clicked(GTK_BUTTON(rejoined.Button(chat::kJoinControl)->ButtonWidget()));
    rejoined.Until([&] {
      f.Pump();
      return AtTranscriptAnchor(rejoined, anchor);
    });
    rejoined.session.Stop();

    f.stage = "capture native maximization";
    CHECK(!NativeMaximized(f));
    gtk_window_maximize(GTK_WINDOW(f.Window()));
    f.Until([&] {
      return NativeMaximized(f) && f.session.Mirror()->WindowMaximized();
    });
    f.session.Stop();
    CHECK(std::filesystem::exists(profiles / "host/local/user.bin"));
    CHECK(!std::filesystem::exists(profiles / "host/user.bin"));
    CHECK(!std::filesystem::exists(profiles / "host/transport/user.bin"));
  }
  {
    Fixture f{profiles / "host", hub};
    f.stage = "restore maximized native window from LOCAL";
    f.session.Start();
    f.Until([&] { return f.session.Mirror() != nullptr; });
    CHECK(f.session.Mirror()->editing.draft.empty() &&
          f.session.Mirror()->connection.messages.empty());
    CHECK(f.session.Mirror()->device_state->appearance.theme ==
          ui::UiThemeMode::kDark);
    CHECK(f.session.Mirror()->WindowMaximized());
    f.Until([&] { return NativeMaximized(f); });
    f.stage = "unmaximize and persist normal mode";
    gtk_window_unmaximize(GTK_WINDOW(f.Window()));
    f.Until([&] {
      return !NativeMaximized(f) && !f.session.Mirror()->WindowMaximized();
    });
    if (x11) {
      auto const expect_frame = "recover X11 normal frame " +
                                std::to_string(saved_x) + "," +
                                std::to_string(saved_y) + " " +
                                std::to_string(saved_width) + "x" +
                                std::to_string(saved_height);
      f.stage = expect_frame.c_str();
      f.Until([&] {
        int width{}, height{}, x{}, y{};
        gtk_window_get_size(GTK_WINDOW(f.Window()), &width, &height);
        gtk_window_get_position(GTK_WINDOW(f.Window()), &x, &y);
        return std::abs(width - saved_width) <= 3 &&
               std::abs(height - saved_height) <= 3 &&
               std::abs(x - saved_x) <= 3 && std::abs(y - saved_y) <= 3;
      });
      f.stage = "normal X11 frame recovered";
    }
    f.session.Stop();
  }
  {
    Fixture f{profiles / "host", hub};
    f.stage = "restore ordinary mode from matching S0 LOCAL";
    f.session.Start();
    f.Until([&] {
      return f.session.Mirror() && gtk_widget_get_mapped(f.Window());
    });
    f.PumpFor(400ms);
    CHECK(!NativeMaximized(f) && !f.session.Mirror()->WindowMaximized());
    CHECK(f.session.Mirror()->device_state->appearance.theme ==
          ui::UiThemeMode::kDark);
    f.session.Stop();
  }
  std::cout << "PASS GTK " << (x11 ? "X11 keyboard" : "GTK entry activation")
            << ", host and client composition, accessibility, appearance and DPI, "
               "copy command, join, bidirectional local delivery, focus, resize, "
               "stable idle layout, RAM restart, transcript anchor on reconnect, "
               "and S0 LOCAL cold restore and maximization"
            << (x11 ? " including window bounds\n" : "\n");
}
