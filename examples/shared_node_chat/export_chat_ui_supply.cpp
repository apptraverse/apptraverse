#include <filesystem>
#include <iostream>
#include <string_view>
#include <vector>

#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/noninteractive_crt.h"
#include "chat_ui_model.h"
#ifdef _WIN32
#  include "chat_windows_presenter.h"
#endif
#ifdef APPTRAVERSE_CHAT_UI_GTK_EXPORT
#  include "apptraverse/platform/linux/linux_ui_registration.h"
#  include "linux/chat_linux_ui_factories.h"
#endif

namespace {
using namespace apptraverse::chat::gui;

int ExportUiSupply(std::filesystem::path const& path) {
  ae::RamDomainStorage backing;
  BuildUiBacking(backing);
  auto const objects = apptraverse::CollectStoredObjectIds(backing);
  std::vector<ae::ObjId> constants;
  for (auto id : objects)
    if (backing.IsConstantObject(id)) constants.push_back(id);
  if (apptraverse::WriteEmbeddedDistilledSupplyHeader(
          path, "shared_chat_ui", "APPTRAVERSE_SHARED_CHAT_UI_SUPPLY_H_",
          RootId(), constants, backing, objects)) {
    return 0;
  }
  std::cerr << "Could not write Shared Chat UI supply to " << path << '\n';
  return 1;
}
}  // namespace

int main(int argc, char** argv) {
  apptraverse::EnableNoninteractiveCrt();
  EnsureUiRegistration();
#ifdef _WIN32
  if (argc == 3 && std::string_view{argv[1]} == "--windows") {
    apptraverse::chat::ConfigureChatWindowsPresentation(
        apptraverse::ui::UiLanguage::kEnglish);
    return ExportUiSupply(std::filesystem::path{argv[2]});
  }
#endif
#ifdef APPTRAVERSE_CHAT_UI_GTK_EXPORT
  if (argc == 3 && std::string_view{argv[1]} == "--gtk") {
    apptraverse::ui::linux::EnsureLinuxUiPresenterRegistration();
    ConfigureUiFactories(ChatLinuxUiFactories());
    return ExportUiSupply(std::filesystem::path{argv[2]});
  }
#endif
  if (argc != 2 || std::string_view{argv[1]}.starts_with("--")) {
    apptraverse::WriteFatalStderr("Expected [--windows or --gtk] OUTPUT.h\n");
    return 2;
  }
  ConfigureUiFactories(HeadlessUiFactories());
  return ExportUiSupply(std::filesystem::path{argv[1]});
}
