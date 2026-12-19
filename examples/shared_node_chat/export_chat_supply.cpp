#include <iostream>
#include <string_view>
#include "apptraverse/chat_supply_export.h"
int main(int argc, char** argv) {
  if (argc == 3 && std::string_view{argv[1]} == "--local-events")
    return apptraverse::chat::ExportChatLocalEventSupply(argv[2]) ? 0 : 1;
  if (argc != 2) {
    std::cerr << "Usage: chat-supply-exporter [--local-events] OUTPUT.h\n";
    return 2;
  }
  return apptraverse::chat::ExportChatInitialSupply(argv[1]) ? 0 : 1;
}
