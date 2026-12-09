#include "editor_debug.h"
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
  if(argc!=2){std::cerr<<"Usage: shared_editor_ui_replay RECORD\n";return 2;}
  editor::EditorDebugRecord record;
  if(!editor::ReadEditorDebugRecord(std::filesystem::u8path(argv[1]),record)||
      record.source!="ui-publication"||record.event_or_publication.empty()){
    std::cerr<<"A native UI publication recording is required\n";return 2;
  }
  editor::gui::EnsureUiRegistration();editor::gui::ConfigurePortableFactories();
  ModelObjectProxy proxy{[](auto){std::abort();}};
  std::cout<<"Replaying UI recording "<<record.id<<" sequence "<<record.sequence<<std::endl;
  ApplicationUiSession replay{record.before.empty()?record.event_or_publication:record.before,
      nullptr,proxy,nullptr,false};
  if(!record.before.empty())replay.ApplyStructural(record.event_or_publication);
  if(replay.root().obj_id!=editor::gui::RootId())return 3;
  std::cout<<"PASS actual native publication applied to an independent unmounted mirror\n";
}
