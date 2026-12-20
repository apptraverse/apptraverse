#include "editor_debug.h"
#include "editor_model.h"
#include "editor_session.h"
#include "editor_ui_model.h"
#include "editor_supply_presenters.h"
#include "apptraverse/application_ui_session.h"
#include "apptraverse/application_model_session.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/shared_graph.h"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <future>
#include <iostream>
#include <memory>
#include <thread>
using namespace apptraverse;
namespace editor=apptraverse::example::shared_editor;
namespace gui=editor::gui;

namespace {
constexpr char kCheckpointText[] = "checkpoint \xF0\x9F\x8C\x8D";
constexpr auto kWait = std::chrono::seconds{12};

std::unique_ptr<editor::EditorSession> MakeOfflineSession(
    std::filesystem::path const& profile) {
  auto session = std::make_unique<editor::EditorSession>(profile, "Diagnostic fixture",
      [] {}, editor::EditorSession::PrepareProfile{}, editor::EditorSession::FlushProfile{},
      [](std::filesystem::path const&) -> ConnectionAdapters {
        std::cerr << "Offline fault fixture requested a transport\n";
        std::exit(EXIT_FAILURE);
      });
  session->EnableOfflineAudit();
  return session;
}

template <typename Predicate>
bool WaitFor(editor::EditorSession& session, Predicate predicate) {
  auto const deadline = std::chrono::steady_clock::now() + kWait;
  do {
    if (predicate(session.View())) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds{10});
  } while (std::chrono::steady_clock::now() < deadline);
  std::cerr << "Unexpected document state: " << session.View().status << '\n';
  return false;
}

int CrashModel(std::filesystem::path const& profile, std::filesystem::path const& file) {
  auto session = MakeOfflineSession(profile);
  session->SetFaultRecorder([file](editor::EditorDebugRecord const& record) {
    if (record.failure.empty()) return true;
    if (record.source != "model-event" || record.scenario != "local-model-apply-fault" ||
        !editor::WriteEditorDebugRecord(file, record)) return false;
    std::cout << "Fault ingress durable before model Apply" << std::endl;
    return true;
  });
  session->Start();
  if (!WaitFor(*session, [](auto const& view) { return view.ready && view.in_room; })) return 3;
  session->EditText(session->View().revision, kCheckpointText);
  if (!WaitFor(*session, [](auto const& view) {
        return view.text == kCheckpointText && view.can_undo;
      })) return 3;

  auto persisted = std::make_shared<std::promise<bool>>();
  auto saved = persisted->get_future();
  session->Checkpoint([persisted](bool ok) { persisted->set_value(ok); });
  if (saved.wait_for(kWait) != std::future_status::ready || !saved.get()) {
    std::cerr << "Could not checkpoint the document before the model fault\n";
    return 3;
  }

  session->CrashModel();
  std::this_thread::sleep_for(kWait);
  std::cerr << "The model fault did not abort: " << session->View().status << '\n';
  return 4;
}

bool VerifyModelFault(std::filesystem::path const& profile,
                      editor::EditorDebugRecord const& record) {
  SharedGraphSnapshot before, ingress;
  if (record.source != "model-event" || record.scenario != "local-model-apply-fault" ||
      record.failure.empty() || !DeserializeSharedGraph(record.before, before) ||
      !DeserializeSharedGraph(record.event_or_publication, ingress) ||
      before.root_id != record.target ||
      !ValidateSharedGraphSnapshot(before, editor::Document::kClassId) ||
      !ValidateSharedGraphSnapshot(ingress, editor::CrashDocumentEvent::kClassId)) {
    std::cerr << "Invalid recorded native model fault graphs\n";
    return false;
  }

  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  ae::Ptr<ae::Obj> target, event;
  if (!ImportSharedGraphNewObjects(before, domain, storage, target) ||
      !ImportSharedGraphNewObjects(ingress, domain, storage, event)) return false;
  auto& document = static_cast<editor::Document&>(*target);
  auto const& fault = static_cast<editor::CrashDocumentEvent&>(*event);
  if (document.TextUtf8() != kCheckpointText || fault.CanApplyTo(document)) return false;
  auto const origin = fault.origin_id();
  if (!origin.is_valid() || origin == fault.obj_id || !before.layers.contains(origin)) {
    std::cerr << "Missing supplied origin for the recorded fault Event\n";
    return false;
  }
  ae::DomainGraph graph{&domain};
  auto prefab = graph.LoadRoot(origin);
  if (!prefab || prefab->GetClassId() != editor::CrashDocumentEvent::kClassId) return false;

  auto session = MakeOfflineSession(profile);
  session->Start();
  if (!WaitFor(*session, [](auto const& view) {
        return view.ready && view.in_room && view.text == kCheckpointText && view.can_undo;
      })) return false;
  session->Undo();
  if (!WaitFor(*session, [](auto const& view) { return view.text.empty() && view.can_redo; })) return false;
  session->Redo();
  return WaitFor(*session, [](auto const& view) { return view.text == kCheckpointText && view.can_undo; });
}
}

int main(int argc,char** argv){
  EnableNoninteractiveCrt();if(argc!=3)return 2;
  gui::EnsureUiRegistration();gui::ConfigurePortableFactories();
  std::string mode=argv[1];std::filesystem::path profile=std::filesystem::u8path(argv[2]);
  auto file=profile/"last-fault.atd";
  if (mode == "crash-model") return CrashModel(profile, file);
  if(mode=="verify-model"||mode=="verify-ui"||mode=="verify-ui-logic"){
    editor::EditorDebugRecord record;if(!editor::ReadEditorDebugRecord(file,record))return 3;
    if(mode=="verify-model"){
      if (!VerifyModelFault(profile, record)) return 3;
    }else{
      ModelObjectProxy proxy{[](auto){std::abort();}};
      ApplicationUiSession restored{record.before,nullptr,proxy,nullptr,false};
      if(static_cast<gui::EditorUi const&>(restored.root()).view.text!="checkpoint \xF0\x9F\x8C\x8D")return 3;
    }
    std::cout<<"PASS cold native checkpoint and bounded pre-Apply recording\n";return 0;
  }
  editor::EditorDebugRecord record;record.id=editor::NewEditorDebugId();record.sequence=1;
  if(mode=="crash-ui"||mode=="crash-ui-logic"){
    ae::RamDomainStorage backing;gui::BuildUiBacking(backing);ae::Domain domain{backing};auto root=LoadApplication<gui::EditorUi>(domain,gui::RootId());
    editor::EditorView view;view.text="checkpoint \xF0\x9F\x8C\x8D";root->Accept(view);
    ByteSink good;SerializeInitialPublication(*root,good);
    ModelObjectProxy proxy{[](auto){std::abort();}};ApplicationUiSession mirror{good.bytes,nullptr,proxy,nullptr,false};
    if(mode=="crash-ui-logic"){
      auto event = gui::MakeUiLogicFaultEvent(*root, 393);
      if (event->CanApplyTo(*root) || event.id() == event->origin_id() ||
          event->origin_id() != gui::kUiLogicFaultEventPrefabId) return 3;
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
