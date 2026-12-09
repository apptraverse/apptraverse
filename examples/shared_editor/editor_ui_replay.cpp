#include "editor_debug.h"
#include "editor_debug_replay.h"
#include "editor_ui_model.h"
#include "editor_supply_presenters.h"
#include "apptraverse/application_ui_session.h"
#include "apptraverse/noninteractive_crt.h"
#include <iostream>

// Replays the actual captured native ingress in an independent UI mirror. Native
// views remain unmounted; no network/profile/credentials or live model are used.
int main(int argc,char** argv){
  using namespace apptraverse;
  namespace editor=apptraverse::example::shared_editor;
  EnableNoninteractiveCrt();
  if(argc!=2){std::cerr<<"Usage: shared_editor_debug_replay RECORD\n";return 2;}
  editor::EditorDebugRecord record;
  if(!editor::ReadEditorDebugRecord(std::filesystem::u8path(argv[1]),record)){
    std::cerr<<"A native editor recording is required\n";return 2;
  }
  editor::gui::EnsureUiRegistration();editor::gui::ConfigurePortableFactories();
  std::cout<<"Replaying recording "<<record.id<<" source "<<record.source<<" sequence "<<record.sequence<<std::endl;
  if(!editor::ReplayEditorDebugRecord(record))return 70;
  std::cout<<"PASS actual native ingress replayed in an independent runtime\n";
}
