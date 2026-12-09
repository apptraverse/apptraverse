#include "editor_ui_model.h"
#include "editor_supply_presenters.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "apptraverse/application_ui_session.h"
#include "apptraverse/application_model_session.h"
#include "apptraverse/embedded_distilled_domain.h"
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/single_file_user_storage.h"
#include "generated/editor_ui_supply.h"
using namespace apptraverse;
namespace editor = apptraverse::example::shared_editor;
namespace gui = editor::gui;
#define CHECK(value) do { if (!(value)) { std::cerr << "CHECK " #value " line " << __LINE__ << '\n'; std::abort(); } } while (false)
int main() {
  EnableNoninteractiveCrt();
  gui::EnsureUiRegistration();
  gui::ConfigurePortableFactories();
  ae::RamDomainStorage backing;
  gui::BuildUiBacking(backing);
  ae::Domain domain{backing};
  auto root = LoadApplication<gui::EditorUi>(domain, gui::RootId());
  root->SetImmediateEventCompaction(true);
  CHECK(root->presenter && root->layout_state && root->device_state);
  CHECK(root->presenter->window.id() == gui::RootId());
  CHECK(root->texts.size() == 9 && root->buttons.size() == 7 && root->presenters.size() == 16);
  std::vector<ModelObjectProxy::ModelWork> work;
  ModelObjectProxy proxy{[&](auto command) { work.push_back(std::move(command)); }};
  unsigned edits{}, moves{}, undos{}, redos{}, joins{};
  root->edit = [&](auto revision, std::string text, auto sequence) {
    CHECK(revision == 42 && text == "local input" && sequence == 7); ++edits;
  };
  root->caret = [&](auto revision, auto start, auto end) {
    CHECK(revision == 42 && start == 2 && end == 4); ++moves;
  };
  root->undo = [&] { ++undos; }; root->redo = [&] { ++redos; };
  root->join = [&](std::string value) { CHECK(value == "host-id"); ++joins; };
  editor::EditorView view;
  view.ready = true; view.local_uid = "local"; view.status = "Ready";
  root->Accept(view);
  root->EditInvite("host-id");root->Action(gui::kJoin);CHECK(joins == 1);
  view.in_room = true; view.text = "A\xF0\x9F\x98\x80\nB"; view.revision = 42;
  view.can_undo = true; view.can_redo = true;
  view.carets = {{"remote-a", "Alice", 0, 2}, {"remote-b", "Борис", 2, 3}};
  root->Accept(view);
  auto document = *std::find_if(root->texts.begin(), root->texts.end(), [](auto const& text) { return text->role == gui::kDocument; });
  CHECK(document->document.carets == view.carets && document->text == view.text);
  proxy.Invoke(gui::RootId(), &gui::EditorUi::ReplaceText, std::uint64_t{42}, std::string{"local input"}, std::uint64_t{7});
  proxy.Invoke(gui::RootId(), &gui::EditorUi::MoveCaret, std::uint64_t{42}, std::uint64_t{2}, std::uint64_t{4});
  proxy.Invoke(gui::RootId(), &gui::EditorUi::Action, gui::kUndo);
  proxy.Invoke(gui::RootId(), &gui::EditorUi::Action, gui::kRedo);
  CHECK(edits == 0 && moves == 0 && undos == 0 && redos == 0 && work.size() == 4);
  for (auto& command : work) command(domain);
  work.clear();
  CHECK(edits == 1 && moves == 1 && undos == 1 && redos == 1);
  CHECK(root->view.text == view.text); // Only authoritative publication changes the projection.
  unsigned authentications{};
  std::string const secret="transient-password-never-published";
  root->authenticate=[&](bool create,std::string email,std::string password){CHECK(!create&&email=="alice@example.test"&&password==secret);++authentications;};
  root->EditAccount("alice@example.test");root->Action(gui::kLogin);
  CHECK(authentications==0&&root->credential_request==1);
  proxy.Invoke(gui::RootId(),&gui::EditorUi::SubmitCredentials,gui::kLogin,secret);
  CHECK(authentications==0&&work.size()==1);work.front()(domain);work.clear();CHECK(authentications==1);
  unsigned notifications{};
  root->BindMaterializedChangeNotifier(&notifications, [](void* opaque, Node&) { ++*static_cast<unsigned*>(opaque); });
  root->Accept(view);CHECK(notifications == 0);
  view.carets[0].end = 4;root->Accept(view);CHECK(notifications > 0);
  root->ClearMaterializedChangeNotifier();
  CHECK(document->document.carets[0].end == 4);
  ByteSink first;SerializeInitialPublication(*root, first);
  CHECK(std::search(first.bytes.begin(),first.bytes.end(),secret.begin(),secret.end())==first.bytes.end());
  {
    ApplicationUiSession ui_session{first.bytes, nullptr, proxy};
    auto const& mirror = static_cast<gui::EditorUi const&>(ui_session.root());
    CHECK(&mirror != &*root && mirror.view == root->view);
    CHECK(!mirror.edit && !mirror.caret && !mirror.undo && !mirror.redo && !mirror.join && !mirror.authenticate);
    CHECK(mirror.texts.back()->owner.id() == gui::RootId());
    CHECK(mirror.presenter->presentation_loaded);
    // Another native publication replays deterministically into an independent mirror.
    view.text = "remote update";view.revision = 43;root->Accept(view);
    ByteSink incremental;SerializeStructuralNodePublication(*root, incremental, PublicationObjectSource::CanonicalGraph);
    ui_session.ApplyStructural(incremental.bytes);
    CHECK(mirror.view == view && edits == 1 && moves == 1 && undos == 1 && redos == 1);
  }
  std::vector<ui::UiLayoutMeasurement> measurements;
  for (auto id : {gui::kUid, gui::kInvite, gui::kJoin, gui::kUndo, gui::kRedo, gui::kDocument, gui::kStatus,gui::kEmail,gui::kPassword,gui::kLogin,gui::kRegister,gui::kLogout,gui::kInviteUser,gui::kShareInvite,gui::kEmailLabel,gui::kPasswordLabel}) measurements.push_back({id, 20, 24, 80, 28});
  auto layout = ui::ComputeUiConstraintLayout(root->layout_state->EffectiveRoot(), 393, 500, measurements);
  CHECK(layout.valid && layout.controls.size() == 14 && !layout.overflow_x);
  {
    ae::RamDomainStorage supplied, user;
    auto const& graph = embedded_distilled::shared_editor_ui::kEmbeddedGraph;
    InstallEmbeddedDistilledBacking(supplied, graph);
    OverlayDomainStorage overlay{user, supplied, EmbeddedSupplyConstantIdSet(graph)};
    ae::Domain consumer{overlay};
    auto supplied_root = LoadApplication<gui::EditorUi>(consumer, gui::RootId());
    CHECK(supplied_root->texts.size() == 9 && supplied_root->buttons.size() == 7);
    CHECK(supplied_root->presenter->window.id() == gui::RootId());
    CHECK(supplied_root->layout_state && supplied_root->device_state);
    CHECK(supplied_root->texts[2]->role == gui::kDocument && supplied_root->view.text.empty());
  }
  std::cout << "Editor UI PASS: queued proxy Events, authoritative text, named scalar carets, isolated mirror, replay, native constraint slots\n";
}
