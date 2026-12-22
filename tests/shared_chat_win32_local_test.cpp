#include <windows.h>
#include <objbase.h>
#include <oleacc.h>
#ifdef RegisterClass
#  undef RegisterClass
#endif

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/windows/win_presentation_host.h"
#include "chat_controls.h"
#include "chat_memory_transport.h"
#include "chat_ui_session.h"
#include "chat_windows_presenter.h"

namespace {
using namespace std::chrono_literals;
using namespace apptraverse;
using namespace apptraverse::chat;
constexpr char kHostId[] = "a1111111-1111-4111-8111-111111111111";
constexpr char kClientId[] = "b2222222-2222-4222-8222-222222222222";

void Require(bool ok, char const* message) {
  if (ok) return;
  std::cerr << message << '\n';
  std::abort();
}

std::wstring AccessibleName(HWND control) {
  IAccessible* object{};
  if (FAILED(AccessibleObjectFromWindow(control, OBJID_CLIENT,
                                        IID_IAccessible,
                                        reinterpret_cast<void**>(&object))))
    return {};
  VARIANT self{};
  self.vt = VT_I4;
  self.lVal = CHILDID_SELF;
  BSTR name{};
  auto result = object->get_accName(self, &name);
  std::wstring value = SUCCEEDED(result) && name ? name : L"";
  SysFreeString(name);
  object->Release();
  return value;
}

struct Peer {
  ui::windows::WinPresentationHost presenter;
  gui::Session session;
  WinChatTranscript transcript;
  HWND window{};

  Peer(std::filesystem::path path, std::string name, bool host, test::Hub& hub,
       std::string id, std::string invite = {})
      : session{std::move(path), std::move(name), host, std::move(invite), [] {}, true,
                {}, {}, test::Adapters(hub, std::move(id))} {
    session.Start();
  }

  HWND Control(int id) {
    auto control = GetDlgItem(window, id);
    Require(control != nullptr, "Missing native chat control");
    return control;
  }

  void Click(int id) {
    auto control = Control(id);
    Require(IsWindowEnabled(control), "Native button is disabled");
    SendMessageW(window, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED),
                 reinterpret_cast<LPARAM>(control));
  }

  void Apply() {
    if (session.ApplyPublication(&presenter))
      transcript.Apply(*session.Mirror(), session.Proxy());
  }
};

void Pump(Peer& host, Peer* client) {
  host.Apply();
  if (client) client->Apply();
  MSG message;
  while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
}

template <typename Ready>
void Until(Peer& host, Peer* client, char const* stage, Ready ready) {
  auto const limit = std::chrono::steady_clock::now() + 25s;
  do {
    Pump(host, client);
    if (ready()) return;
    std::this_thread::sleep_for(2ms);
  } while (std::chrono::steady_clock::now() < limit);
  Require(false, stage);
}

void CheckLayout(Peer& peer, bool host) {
  Require(bool(IsWindowVisible(peer.Control(kUidControl))) == host &&
              bool(IsWindowVisible(peer.Control(kHostControl))) == host &&
              bool(IsWindowVisible(peer.Control(kInviteControl))) != host &&
              bool(IsWindowVisible(peer.Control(kJoinControl))) != host,
          "Host and client connection controls differ from the graph");
  RECT people{}, messages{}, editor{}, send{};
  Require(GetWindowRect(peer.Control(kParticipantsControl), &people) &&
              GetWindowRect(peer.Control(kMessagesControl), &messages) &&
              GetWindowRect(peer.Control(kInputControl), &editor) &&
              GetWindowRect(peer.Control(kSendControl), &send),
          "Cannot measure native chat controls");
  Require(people.left < messages.left && messages.top < editor.top &&
              editor.left < send.left,
          "Native participants, transcript, composer and Send are misordered");
  Require((GetWindowLongPtrW(peer.Control(kMessagesControl), GWL_STYLE) &
           ES_READONLY) != 0, "Native transcript must be read-only");
  Require(AccessibleName(peer.Control(kParticipantsControl)) == L"Participants" &&
              AccessibleName(peer.Control(kInputControl)) == L"Message",
          "Native participants and composer need distinct accessible labels");
  std::cout << (host ? "Host" : "Client")
            << " native controls: endpoint "
            << (host ? "101/102" : "103/104")
            << ", participants 105 at " << people.left << ',' << people.top
            << ", transcript 106 at " << messages.left << ',' << messages.top
            << ", composer 107 at " << editor.left << ',' << editor.top
            << ", Send 108 at " << send.left << ',' << send.top << '\n';
}

void Send(Peer& peer, wchar_t const* text, bool via_enter) {
  auto input = peer.Control(kInputControl);
  Require(SetWindowTextW(input, text) != 0,
          "Cannot enter native message");
  if (via_enter)
    SendMessageW(input, WM_KEYDOWN, VK_RETURN, 0);
  else
    peer.Click(kSendControl);
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
  apptraverse::EnableNoninteractiveCrt();
  bool const checkpoint = argc == 3 && std::wstring_view{argv[2]} == L"--checkpoint";
  Require((argc == 2 || checkpoint) && !std::filesystem::exists(argv[1]),
          "Usage: apptraverse_shared_chat_win32_local_test NEW_PROFILE [--checkpoint]");
  Require(_putenv_s("APPTRAVERSE_SHARED_NODE_CHECKPOINT_INTERVAL_MS",
                    checkpoint ? "" : "disabled") == 0,
          "Cannot configure chat fixture checkpoint policy");
  Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)),
          "Cannot initialize Win32 accessibility");
  auto profile = std::filesystem::absolute(argv[1]);
  gui::EnsureUiRegistration();
  ConfigureChatWindowsPresentation(ui::UiLanguage::kEnglish);
  test::Hub hub;
  {
    Peer host{profile / "host", "FixtureHost", true, hub, kHostId};
    Peer client{profile / "client", "FixtureClient", false, hub, kClientId};
    Until(host, &client, "Waiting for real Win32 chat windows", [&] {
      host.window = FindWindowW(kWindowClass, L"SharedNode Chat - FixtureHost");
      client.window = FindWindowW(kWindowClass, L"SharedNode Chat - FixtureClient");
      return host.window && client.window &&
             host.session.TransportView().in_room &&
             IsWindowEnabled(client.Control(kJoinControl));
    });
    CheckLayout(host, true);
    CheckLayout(client, false);
    Require(SetWindowTextW(client.Control(kInviteControl),
                          L"a1111111-1111-4111-8111-111111111111") != 0,
            "Cannot enter host ID");
    client.Click(kJoinControl);
    Until(host, &client, "Joining the local room", [&] {
      return client.session.TransportView().in_room &&
             host.session.TransportView().participants.size() == 2;
    });
    Send(client, L"Win32 client", true);
    Send(host, L"Win32 host", false);
    Until(host, &client, "Waiting for bidirectional native delivery", [&] {
      for (auto peer : {&host, &client}) {
        wchar_t text[512]{};
        GetWindowTextW(peer->Control(kMessagesControl), text, 512);
        std::wstring_view value{text};
        if (value.find(L"Win32 host") == value.npos ||
            value.find(L"Win32 client") == value.npos)
          return false;
      }
      return true;
    });
    if (checkpoint) {
      auto const expected = client.session.Mirror()->connection.messages;
      client.session.Stop();
      host.session.Stop();
      Peer reopened{profile / "client", "FixtureClient", false, hub, kClientId, kHostId};
      Until(reopened, nullptr, "Restoring the Win32 transcript from the local checkpoint", [&] {
        reopened.window = FindWindowW(kWindowClass, L"SharedNode Chat - FixtureClient");
        auto const* model = reopened.session.Mirror();
        if (!reopened.window || !model || model->connection.messages != expected) return false;
        wchar_t text[512]{};
        GetWindowTextW(reopened.Control(kMessagesControl), text, 512);
        std::wstring_view value{text};
        return value.find(L"Win32 host") != value.npos &&
               value.find(L"Win32 client") != value.npos;
      });
      reopened.session.Stop();
      CoUninitialize();
      std::cout << "PASS Win32 visible transcript restored from default checkpoint\n";
      return 0;
    }
    std::string long_message;
    for (int line = 0; line < 55; ++line)
      long_message += "Numbered line " + std::to_string(line) +
                      " in the fixture transcript with a stable event ID.\n";
    host.session.Proxy().Invoke(gui::RootId(), &gui::ChatUi::EditDraft, long_message);
    host.session.Proxy().Invoke(gui::RootId(), &gui::ChatUi::Send);
    auto const messages = client.Control(kMessagesControl);
    Until(host, &client, "Waiting for a scrollable Win32 transcript", [&] {
      return client.session.Mirror()->message_ids.size() == 3 &&
             SendMessageW(messages, EM_GETFIRSTVISIBLELINE, 0, 0) > 8;
    });
    SendMessageW(messages, WM_VSCROLL, SB_TOP, 0);
    for (int i = 0; i < 7; ++i) SendMessageW(messages, WM_VSCROLL, SB_LINEDOWN, 0);
    auto const first_line = SendMessageW(messages, EM_GETFIRSTVISIBLELINE, 0, 0);
    Until(host, &client, "Observing the native transcript anchor", [&] {
      return client.session.Mirror()->TranscriptScroll().text_byte_offset > 0;
    });
    auto const anchor = client.session.Mirror()->TranscriptScroll();
    client.session.Stop();
    {
      Peer reopened{profile / "client", "FixtureClient", false, hub, kClientId, kHostId};
      Until(host, &reopened, "Restoring the native transcript from peer history", [&] {
        reopened.window = FindWindowW(kWindowClass, L"SharedNode Chat - FixtureClient");
        auto const* model = reopened.session.Mirror();
        return reopened.window && model->ResolveTranscriptScroll() &&
               model->TranscriptScroll() == anchor &&
               SendMessageW(reopened.Control(kMessagesControl), EM_GETFIRSTVISIBLELINE,
                            0, 0) == first_line;
      });
    }
    auto device = host.session.Mirror()->device_state.id();
    host.session.Proxy().Invoke(device, &ui::UiDeviceState::SetAppearance,
                                 ui::UiAppearancePreferences{ui::UiThemeMode::kDark, true});
    ShowWindow(host.window, SW_MAXIMIZE);
    Until(host, nullptr, "Publishing appearance and maximization", [&] {
      auto const* model = host.session.Mirror();
      return model->device_state->appearance.theme == ui::UiThemeMode::kDark &&
             static_cast<ChatDesktopWindowPresenter const&>(*model->presenter)
                 .show_state->maximized;
    });
  }
  {
    Peer restored{profile / "host", "FixtureHost", true, hub, kHostId};
    Until(restored, nullptr, "Restoring Win32 LOCAL", [&] {
      restored.window = FindWindowW(kWindowClass, L"SharedNode Chat - FixtureHost");
      auto const* model = restored.session.Mirror();
      return restored.window && IsZoomed(restored.window) &&
             model->device_state->appearance.theme == ui::UiThemeMode::kDark &&
             model->device_state->appearance.soften_dark;
    });
    Require(restored.session.TransportView().messages.empty(),
            "Chat history survived in device-local storage");
  }
  CoUninitialize();
  std::cout << "PASS Win32 local peers, layout, send, LOCAL theme, maximization and transcript\n";
}
