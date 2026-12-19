#include <filesystem>
#include <string_view>

#include "chat_ui_session.h"

int main(int argc, char** argv) {
  using namespace apptraverse::chat::gui;
  if (argc == 3 && std::string_view{argv[1]} == "--companion-supply") {
    EnsureUiRegistration();
    return ExportUiCompanionSupply(std::filesystem::path{argv[2]});
  }
  if (argc != 2) return 2;
  EnsureUiRegistration();
  ConfigureUiFactories(HeadlessUiFactories());
  return ExportUiSupply(std::filesystem::path{argv[1]});
}
