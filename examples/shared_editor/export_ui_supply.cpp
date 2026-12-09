#include "editor_supply_presenters.h"
#include <iostream>
#include "apptraverse/noninteractive_crt.h"
int main(int argc,char** argv) {
  apptraverse::EnableNoninteractiveCrt();
  if(argc!=2){std::cerr<<"Usage: apptraverse_shared_editor_supply_exporter HEADER\n";return 2;}
  apptraverse::example::shared_editor::gui::EnsureUiRegistration();
  apptraverse::example::shared_editor::gui::ConfigurePortableFactories();
  return apptraverse::example::shared_editor::gui::ExportUiSupply(argv[1]);
}
