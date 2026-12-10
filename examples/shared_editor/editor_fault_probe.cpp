#include "editor_debug.h"
#include "editor_model.h"
#include "editor_ui_model.h"
#include "editor_supply_presenters.h"
#include "apptraverse/application_ui_session.h"
#include "apptraverse/application_model_session.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_graph.h"
#include "apptraverse/single_file_user_storage.h"
#include <iostream>
using namespace apptraverse;
namespace editor=apptraverse::example::shared_editor;
namespace gui=editor::gui;
int main(int argc,char** argv){
  EnableNoninteractiveCrt();if(argc!=3)return 2;
  gui::EnsureUiRegistration();gui::ConfigurePortableFactories();
  std::string mode=argv[1];std::filesystem::path profile=std::filesystem::u8path(argv[2]);
  auto file=profile/"last-fault.atd";
  if(mode=="verify-model"||mode=="verify-ui"||mode=="verify-ui-logic"){
    editor::EditorDebugRecord record;if(!editor::ReadEditorDebugRecord(file,record))return 3;
    if(mode=="verify-model"){
      ae::RamDomainStorage saved;if(!LoadUserStorageFile(saved,profile/"replica"))return 3;
      ae::Domain domain{saved};auto document=LoadApplication<editor::Document>(domain,record.target);
      if(document->TextUtf8()!="checkpoint \xF0\x9F\x8C\x8D")return 3;
      apptraverse::SharedGraphSnapshot ingress;if(!DeserializeSharedGraph(record.event_or_publication,ingress))return 3;
      ae::Ptr<ae::Obj> event;if(!ImportSharedGraphNewObjects(ingress,domain,saved,event))return 3;
      if(event->GetClassId()!=editor::CrashDocumentEvent::kClassId||static_cast<Event const&>(*event).CanApplyTo(*document))return 3;
    }else{
      ModelObjectProxy proxy{[](auto){std::abort();}};
      ApplicationUiSession restored{record.before,nullptr,proxy,nullptr,false};
      if(static_cast<gui::EditorUi const&>(restored.root()).view.text!="checkpoint \xF0\x9F\x8C\x8D")return 3;
    }
    std::cout<<"PASS cold native checkpoint and bounded pre-Apply recording\n";return 0;
  }
  editor::EditorDebugRecord record;record.id=editor::NewEditorDebugId();record.sequence=1;
  if(mode=="crash-model"){
    ae::RamDomainStorage storage;ae::Domain domain{storage};
    auto link=SharedLinkDescriptor::ptr::Create(ae::CreateWith{domain});link->endpoint_uid="fault-probe";InitializeRuntimeNode(*link);
    auto document=editor::CreateDocument(domain,{link},"fault-probe","Diagnostic fixture");
    auto edit=editor::ReplaceEvent::ptr::Create(ae::CreateWith{domain});
    if(!document->PrepareReplace(*edit,0,0,"checkpoint \xF0\x9F\x8C\x8D","fault-probe"))return 3;
    document->Commit(edit);
    ae::RamDomainStorage checkpoint;SavePersistedObjectGraphToRam(*document,checkpoint);
    if(!SaveUserStorageFile(checkpoint,profile/"replica"))return 3;
    auto fault=editor::CrashDocumentEvent::ptr::Create(ae::CreateWith{domain});
    record.source="model-event";record.scenario="local-model-apply-fault";record.failure="Intentional Document Apply abort";record.target=document.id();
    if(!SerializeSharedGraph(*document,record.before)||!SerializeSharedGraph(*fault,record.event_or_publication)||!editor::WriteEditorDebugRecord(file,record))return 3;
    std::cout<<"Fault ingress durable before model Apply"<<std::endl;
    document->ArmLocalCrashForDiagnostics();document->Commit(fault);return 4;
  }
  if(mode=="crash-ui"||mode=="crash-ui-logic"){
    ae::RamDomainStorage backing;gui::BuildUiBacking(backing);ae::Domain domain{backing};auto root=LoadApplication<gui::EditorUi>(domain,gui::RootId());
    editor::EditorView view;view.text="checkpoint \xF0\x9F\x8C\x8D";root->Accept(view);
    ByteSink good;SerializeInitialPublication(*root,good);
    ModelObjectProxy proxy{[](auto){std::abort();}};ApplicationUiSession mirror{good.bytes,nullptr,proxy,nullptr,false};
    if(mode=="crash-ui-logic"){
      auto event=gui::CrashUiLogicEvent::ptr::Create(ae::CreateWith{domain});event->width=393;event->trigger_width=393;
      if(event->CanApplyTo(*root))return 3;
      record.source="native-crash";record.scenario="ui-logic-event";record.failure="Intentional UI logic viewport condition";record.target=gui::RootId();record.before=good.bytes;
      if(!SerializeSharedGraph(*event,record.event_or_publication)||!editor::WriteEditorDebugRecord(file,record))return 3;
      std::cout<<"Fault ingress durable before UI logic Apply"<<std::endl;
      root->ArmUiLogicFault();root->Commit(event);return 4;
    }
    ByteSink ingress;SerializeStructuralNodePublication(*root,ingress,PublicationObjectSource::CanonicalGraph);
    record.source="ui-publication";record.scenario="local-ui-publication-fault";record.failure="Intentional truncated native UI publication";record.target=gui::RootId();record.before=good.bytes;record.event_or_publication=ingress.bytes;record.event_or_publication.resize(ingress.bytes.size()/2);
    if(!editor::WriteEditorDebugRecord(file,record))return 3;
    std::cout<<"Fault ingress durable before UI Apply"<<std::endl;
    mirror.ApplyStructural(record.event_or_publication);return 4;
  }
  return 2;
}
