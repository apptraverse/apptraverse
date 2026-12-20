#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <string_view>
#include <thread>
#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/single_file_user_storage.h"
#include "chat_ui_session.h"
#ifdef _WIN32
#  include "apptraverse/platform/windows/win_ui_presenters.h"
#  include "chat_windows_presenter.h"
#endif
#include "../../tests/chat_memory_transport.h"
using namespace apptraverse;
using namespace apptraverse::chat::gui;
using namespace std::chrono_literals;
#define CHECK(condition)                         \
  do {                                           \
    if (!(condition)) {                          \
      std::cerr << "FAILED " #condition << '\n'; \
      std::abort();                              \
    }                                            \
  } while (false)
template <class P>
void Until(Session& session, std::chrono::seconds wait_budget,
           std::string_view operation, P ready) {
  auto limit = std::chrono::steady_clock::now() + wait_budget;
  while (!ready()) {
    if (std::chrono::steady_clock::now() >= limit) {
      std::cerr << "Failed waiting for " << operation << '\n';
      std::abort();
    }
    session.ApplyPublication(nullptr, false);
    std::this_thread::sleep_for(2ms);
  }
}
int main(int argc, char** argv) {
  CHECK(argc == 2 || argc == 3);
  int wait_seconds = 30;
  if (argc == 3) {
    std::string_view value{argv[2]};
    auto const last = value.data() + value.size();
    auto const [end, error] =
        std::from_chars(value.data(), last, wait_seconds);
    CHECK(error == std::errc{} && end == last && wait_seconds > 0);
  }
  auto const wait_budget = std::chrono::seconds{wait_seconds};
  EnableNoninteractiveCrt();
  EnsureUiRegistration();
#ifdef _WIN32
  ui::windows::EnsureWinControlPresenterRegistration();
  chat::EnsureChatWindowsPresenterRegistration();
#endif
  ConfigureUiFactories(HeadlessUiFactories());
  auto profile = std::filesystem::absolute(argv[1]);
  CHECK(!std::filesystem::exists(profile));
  auto const source = profile / "source";
  auto const destination = profile / "destination";
  std::string const draft{"ram-only-draft-unique-marker-2026"};
  chat::test::Hub hub;
  auto adapters =
      chat::test::Adapters(hub, "a1111111-1111-4111-8111-111111111111");
  auto open_profile = [&](std::filesystem::path const& path,
                          ui::UiLanguage language, ui::UiThemeMode theme,
                          TranscriptAnchor const& anchor, bool maximized,
                          bool set_language_at_startup) {
    Session session{path, "Initial Name", false, "", [] {}, true, {}, {}, adapters};
    if (set_language_at_startup) session.SetStartupLanguagePreference(language);
    bool rejected = false;
    session.Checkpoint([&](bool saved) {
      CHECK(!saved);
      rejected = true;
    });
    CHECK(rejected);
    session.Start();
    Until(session, wait_budget, "the initial publication", [&] {
      return session.Mirror() && session.Mirror()->connection.ready;
    });
    if (!set_language_at_startup) {
      session.Proxy().Invoke(PreferencesId(), &ChatPreferences::SetLanguage,
                             std::optional<ui::UiLanguage>{language});
    }
    chat::ChatView history;
    history.ready = true;
    history.messages = {"local transcript line"};
    history.message_records = {{anchor.message_id, "", "", "local transcript line"}};
    session.Proxy().Invoke(RootId(),
        static_cast<void (ChatUi::*)(ChatTransportUpdate)>(&ChatUi::AcceptTransport),
        ChatTransportUpdate{std::move(history)});
    session.Proxy().Invoke(RootId(), &ChatUi::ObserveTranscriptScroll, anchor);
    session.Proxy().Invoke(RootId(), &ChatUi::ObserveWindowMaximized, maximized);
    session.Proxy().Invoke(RootId(), &ChatUi::EditDraft, draft);
    auto const device_id = session.Mirror()->device_state.id();
    session.Proxy().Invoke(
        device_id, &ui::UiDeviceState::SetAppearance,
        ui::UiAppearancePreferences{theme, theme == ui::UiThemeMode::kDark});
    std::promise<bool> done;
    auto future = done.get_future();
    session.Checkpoint([&](bool saved) { done.set_value(saved); });
    Until(session, wait_budget, "the LOCAL checkpoint",
          [&] { return future.wait_for(0ms) == std::future_status::ready; });
    CHECK(future.get());
    std::vector<std::uint8_t> user_bytes, local_bytes;
    CHECK(session.CaptureUser(user_bytes) && session.CaptureLocal(local_bytes));
    ae::RamDomainStorage user, local;
    CHECK(DeserializeUserStorage(user, user_bytes) &&
          DeserializeUserStorage(local, local_bytes));
    CHECK(CollectStoredObjectIds(user).contains(PreferencesId()));
    for (auto id : CollectStoredObjectIds(user)) {
      auto const scope = user.ReadObjectScope(id);
      CHECK(scope && scope->root_id == PreferencesId());
    }
    auto local_ids = CollectStoredObjectIds(local);
    CHECK(local_ids.contains(device_id));
    CHECK(local_ids.contains(TranscriptStateId()));
    CHECK(local_ids.contains(WindowModeStateId()));
    CHECK(!local_ids.contains(PreferencesId()) && !local_ids.contains(RootId()));
    CHECK(!local_ids.contains(session.Mirror()->participants.id()));
    for (auto const& text : session.Mirror()->native.text)
      CHECK(!local_ids.contains(text.id()));
    for (auto const& button : session.Mirror()->native.actions)
      CHECK(!local_ids.contains(button.id()));
    CHECK(std::search(local_bytes.begin(), local_bytes.end(), draft.begin(),
                      draft.end()) == local_bytes.end());
    CHECK(std::search(user_bytes.begin(), user_bytes.end(), draft.begin(),
                      draft.end()) == user_bytes.end());
    CHECK(std::filesystem::exists(path / "user.bin"));
    CHECK(std::filesystem::exists(path / "local" / "user.bin"));
    CHECK(!std::filesystem::exists(path / "transport" / "user.bin"));
    // The native owner may close before applying the next snapshot. The
    // command already accepted by the model still belongs in the final save.
    session.Proxy().Invoke(
        device_id, &ui::UiDeviceState::SetAppearance,
        ui::UiAppearancePreferences{theme, false});
    session.Stop();
    return device_id;
  };
  auto const source_anchor = TranscriptAnchor{"source-message", 4};
  auto const destination_anchor = TranscriptAnchor{"destination-message", 8};
  auto const source_device = open_profile(source, ui::UiLanguage::kRussian,
      ui::UiThemeMode::kDark, source_anchor, true, false);
  auto const destination_device = open_profile(destination, ui::UiLanguage::kEnglish,
      ui::UiThemeMode::kLight, destination_anchor, false, true);

  auto reopen_profile = [&](std::filesystem::path const& path,
                            ui::UiLanguage expected_language,
                            ui::UiThemeMode expected_theme,
                            TranscriptAnchor const& anchor,
                            bool expected_maximized, ae::ObjId device_id) {
    Session session{path, "Fresh Name", false, "", [] {}, true, {}, {}, adapters};
    session.Start();
    Until(session, wait_budget, "the cold publication",
          [&] { return session.Mirror() != nullptr; });
    auto const* root = session.Mirror();
    CHECK(root->editing.name == "Fresh Name" && root->editing.draft.empty());
    CHECK(!root->editing.sending && root->pending_sends.empty() &&
          root->connection.messages.empty());
    CHECK(root->device_state.id() == device_id);
    CHECK(root->profile_state.preferences->language == expected_language);
    CHECK(root->Text(Label::Join) ==
          (expected_language == ui::UiLanguage::kRussian ? "Войти" : "Join"));
    CHECK(root->device_state->appearance.theme == expected_theme);
    CHECK(!root->device_state->appearance.soften_dark);
    CHECK(root->WindowMaximized() == expected_maximized);
    CHECK(root->TranscriptScroll() == anchor);
    CHECK(!root->ResolveTranscriptScroll());
    session.Stop();
  };
  reopen_profile(source, ui::UiLanguage::kRussian, ui::UiThemeMode::kDark,
                 source_anchor, true, source_device);
  reopen_profile(destination, ui::UiLanguage::kEnglish, ui::UiThemeMode::kLight,
                 destination_anchor, false, destination_device);

  auto const local_file = destination / "local" / "user.bin";
  auto read_file = [](std::filesystem::path const& path) {
    std::ifstream input{path, std::ios::binary};
    CHECK(input);
    return std::string{std::istreambuf_iterator<char>{input}, {}};
  };
  auto const original_local = read_file(local_file);
  CHECK(std::filesystem::copy_file(source / "user.bin", destination / "user.bin",
                                 std::filesystem::copy_options::overwrite_existing));
  CHECK(read_file(local_file) == original_local);
  reopen_profile(destination, ui::UiLanguage::kRussian, ui::UiThemeMode::kLight,
                 destination_anchor, false, destination_device);
  std::cout << "PASS: S0 portable USER transfer, distinct LOCAL appearance, "
               "window mode and scroll anchor, current-supply cold restart, "
               "RAM-only room and draft\n";
}
