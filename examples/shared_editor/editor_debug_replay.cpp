#include "editor_debug_replay.h"
#include "editor_ui_model.h"
#include "editor_model.h"
#include "apptraverse/application_ui_session.h"
#include "apptraverse/shared_graph.h"
namespace apptraverse::example::shared_editor {
bool ReplayEditorDebugRecord(EditorDebugRecord const& record){
  if(record.source=="native-crash"&&record.scenario=="ui-logic-event"){
    ModelObjectProxy proxy{[](auto){std::abort();}};ApplicationUiSession replay{record.before,nullptr,proxy,nullptr,false};
    if(replay.root().GetClassId()!=gui::EditorUi::kClassId||replay.root().obj_id!=record.target)return false;
    auto& root=static_cast<gui::EditorUi&>(replay.root());SharedGraphSnapshot ingress;ae::Ptr<ae::Obj> event;
    SharedEventOrigins const origins{{gui::CrashUiLogicEvent::kClassId,
                                     gui::kUiLogicFaultEventPrefabId}};
    if(!DeserializeSharedGraph(record.event_or_publication,ingress)||
        !ImportSharedGraphNewObjects(ingress,*root.domain,root.domain->domain_storage(),event,origins)||event->GetClassId()!=gui::CrashUiLogicEvent::kClassId)return false;
    root.ArmUiLogicFault();return root.ReplayUiDiagnosticEvent(static_cast<Event const&>(*event));
  }
  if(record.source=="ui-publication"){
    if(record.event_or_publication.empty())return false;
    ModelObjectProxy proxy{[](auto){std::abort();}};
    ApplicationUiSession replay{record.before.empty()?record.event_or_publication:record.before,nullptr,proxy,nullptr,false};
    if(!record.before.empty())replay.ApplyStructural(record.event_or_publication);
    return replay.root().obj_id==gui::RootId();
  }
  if(record.source!="model-event")return false;
  EnsureEditorRegistration();SharedGraphSnapshot before,ingress;
  if(!DeserializeSharedGraph(record.before,before)||!DeserializeSharedGraph(record.event_or_publication,ingress)||before.root_id!=record.target)return false;
  ae::RamDomainStorage storage;ae::Domain domain{storage};ae::Ptr<ae::Obj> target,event;
  if(!ImportSharedGraphNewObjects(before,domain,storage,target)||
      ae::Registry::GetRegistry().GenerationDistance(Document::kClassId,target->GetClassId())<0||
      !ImportSharedGraphNewObjects(ingress,domain,storage,event)||
      ae::Registry::GetRegistry().GenerationDistance(Event::kClassId,event->GetClassId())<0)return false;
  auto& document=static_cast<Document&>(*target);
  if(event->GetClassId()==CrashDocumentEvent::kClassId)document.ArmLocalCrashForDiagnostics();
  return document.ReplayDiagnosticEvent(static_cast<Event const&>(*event));
}
}
