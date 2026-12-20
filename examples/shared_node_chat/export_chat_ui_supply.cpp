#include <filesystem>
#include <string_view>

#include "chat_ui_session.h"
#ifdef _WIN32
#  include "chat_windows_presenter.h"
#endif

int main(int argc, char** argv) {
  using namespace apptraverse::chat::gui;
#ifdef _WIN32
  if (argc == 3 && std::string_view{argv[1]} == "--windows") {
    EnsureUiRegistration();
    apptraverse::chat::ConfigureChatWindowsPresentation(
        apptraverse::ui::UiLanguage::kEnglish);
    return ExportUiSupply(std::filesystem::path{argv[2]});
  }
#endif
  if (argc != 2) return 2;
  EnsureUiRegistration();
  ConfigureUiFactories(HeadlessUiFactories());
  return ExportUiSupply(std::filesystem::path{argv[1]});
}
