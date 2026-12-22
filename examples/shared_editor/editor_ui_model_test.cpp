#include "editor_ui_model.h"
#include "editor_supply_presenters.h"
#include "editor_ui_user.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <set>
#include <map>
#include <string_view>
#include "apptraverse/application_ui_session.h"
#include "apptraverse/application_model_session.h"
#include "apptraverse/client_local_state.h"
#include "apptraverse/embedded_distilled_domain.h"
#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/runtime_node.h"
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
static void VerifyNativeAssociations(gui::EditorUi const& app) {
  std::set<unsigned> controls;
  auto& registry=ae::Registry::GetRegistry();
  for(auto const& presenter:app.presenters){
    unsigned id{};
    if(presenter.id()==app.logo.id()){id=app.logo->control_id;CHECK(app.logo->window_presenter.id()==app.presenter.id()&&!app.logo->active);}
    else if(registry.GenerationDistance(ui::UiTextControlPresenter::kClassId,presenter->GetClassId())>=0){
      auto const& native=static_cast<ui::UiTextControlPresenter const&>(*presenter);id=native.control_id;
      auto const& model=static_cast<gui::EditorText const&>(*native.control);CHECK(model.role==id&&model.owner.id()==app.obj_id&&native.window_presenter.id()==app.presenter.id());
    }else if(registry.GenerationDistance(ui::UiPushButtonPresenter::kClassId,presenter->GetClassId())>=0){
      auto const& native=static_cast<ui::UiPushButtonPresenter const&>(*presenter);id=native.control_id;
      auto const& model=static_cast<gui::EditorButton const&>(*native.button);CHECK(model.action==id&&model.owner.id()==app.obj_id&&native.window_presenter.id()==app.presenter.id());
    }else{
      CHECK(registry.GenerationDistance(ui::UiListContainerPresenter::kClassId,presenter->GetClassId())>=0);
      auto const& native=static_cast<ui::UiListContainerPresenter const&>(*presenter);id=native.control_id;
      auto const& model=static_cast<gui::EditorChoice const&>(*native.container);CHECK(model.role==id&&model.owner.id()==app.obj_id&&native.window_presenter.id()==app.presenter.id());
    }
    CHECK(controls.insert(id).second);
  }
  for(unsigned id=gui::kUid;id<=gui::kGoogleLogin;++id)CHECK(controls.contains(id));
}

static std::vector<std::uint8_t> SaveDeviceProfile(
    ae::RamDomainStorage& backing, ui::UiWindowEnvironment const& observation,
    ui::UiAppearancePreferences appearance) {
  ae::RamDomainStorage user, local;
  auto const local_roots = CollectClientLocalRoots(backing);
  ClientLocalDomainStorage routed{user, local, backing, local_roots};
  OverlayDomainStorage overlay{routed, backing};
  ae::Domain model{overlay};
  auto app = LoadApplication<gui::EditorUi>(model, gui::RootId());
  auto device = app->device_state;
  device.Load();
  CHECK(local_roots == std::set<ae::ObjId>{device.id()});

  ui::UiDeviceEnvironment environment;
  environment.monitors = {{observation.monitor_key, {-1400, 0, 1400, 920},
      {-1400, 0, 1400, 880}, true, 0, 60}};
  device->ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup);
  device->ObserveWindow(observation, ui::UiEnvironmentReason::kUserWindowChange);
  device->SetAppearance(appearance);
  CHECK(!device->journal.empty());
  CHECK(device->TryReplayFromBase());
  CHECK(device->appearance == appearance);
  auto const* placement = device->PlacementFor(app.id());
  CHECK(placement && placement->frame_dip == observation.frame_dip);
  CHECK(placement->preferred_monitor == observation.monitor_key);
  CHECK(app->x() == 0 && app->y() == 0 && app->client_width() == 900 &&
        app->client_height() == 620);

  ae::DomainGraph graph{&model, ae::GraphSerializationScope::LocalPersistent};
  CHECK(graph.SaveRoot(device.cached(), device.id()).IsOk());
  CHECK(user.state.empty() && local.state.contains(device.id()));
  for (auto const& [id, layers] : local.state) {
    auto const scope = local.ReadObjectScope(id);
    CHECK(scope && scope->root_id == device.id());
  }
  for (auto const& entry : device->journal) {
    CHECK(local.state.contains(entry.event.id()));
  }
  std::vector<std::uint8_t> bytes;
  CHECK(SerializeUserStorage(local, bytes));
  return bytes;
}

static ae::ObjId CheckAuthoredEventOrigin(
    Event::ptr const& event, ae::RamDomainStorage const& backing) {
  auto loaded = event.Load();
  CHECK(loaded);
  auto const origin = loaded->origin_id();
  CHECK(origin.is_valid() && origin != event.id());
  CHECK(backing.state.contains(origin) && backing.IsConstantObject(origin));
  CHECK(!backing.IsConstantObject(event.id()));
  return origin;
}

static void TestEmbeddedUiLoadOnly() {
  auto const& graph = embedded_distilled::shared_editor_ui::kEmbeddedGraph;
  ae::RamDomainStorage first_supply;
  InstallEmbeddedDistilledBacking(first_supply, graph);
  ui::UiWindowEnvironment const observation{gui::RootId(), "fixture-display", 144, 144,
      {-40, 22, 700, 520}};
  ui::UiAppearancePreferences const appearance{ui::UiThemeMode::kDark, true};
  auto const saved = SaveDeviceProfile(first_supply, observation, appearance);

  ae::RamDomainStorage supply, user, local;
  InstallEmbeddedDistilledBacking(supply, graph);
  CHECK(DeserializeUserStorage(local, saved));
  ClientLocalDomainStorage routed{user, local, supply, CollectClientLocalRoots(supply)};
  OverlayDomainStorage overlay{routed, supply, EmbeddedSupplyConstantIdSet(graph)};
  ae::Domain consumer{overlay};
  auto app = LoadApplication<gui::EditorUi>(consumer, gui::RootId());
  CHECK(app->presenter->window.id() == gui::RootId());
  CHECK(app->layout_state && app->device_state && app->choices.size() == 2);
  VerifyNativeAssociations(*app);
  CHECK(app->texts[2]->role == gui::kDocument && app->view.text.empty());
  app->device_state.Load();
  auto const* placement = app->device_state->PlacementFor(gui::RootId());
  CHECK(placement && placement->frame_dip == observation.frame_dip);
  CHECK(placement->preferred_monitor == observation.monitor_key);
  CHECK(app->device_state->appearance == appearance && user.state.empty());
  auto user_prefabs = gui::EditorUiUserEventPrefabs::ptr::Declare(
      ae::CreateWith{consumer}.with_id(gui::kEditorUiUserEventPrefabsId));
  CHECK(user_prefabs.Load() && user_prefabs->edit.is_valid() &&
        !user_prefabs->edit.is_loaded());
  auto const authored_layers = supply.state;
  auto& title = *app->presenter->title;
  auto const initial_events = title.journal.size();
  gui::SetLocalizedCaption(title, "SharedNode Editor - Test profile");
  gui::SetLocalizedCaption(title, "SharedNode Editor - Test profile");
  gui::SetLocalizedCaption(title, "SharedNode Editor - Testprofil");
  CHECK(title.Resolve(0) == "SharedNode Editor - Testprofil");
  CHECK(title.journal.size() == initial_events + 2);
  auto const title_origin = CheckAuthoredEventOrigin(title.journal[initial_events].event, supply);
  CHECK(CheckAuthoredEventOrigin(title.journal.back().event, supply) == title_origin);
  editor::EditorView view;
  view.ready = true;
  view.in_room = true;
  view.text = "From embedded BACKING";
  view.revision = 1;
  app->Accept(view);
  app->EditAccount("from-supply@example.test");
  CHECK(app->journal.size() == 2);
  auto const& first = app->journal[0].event;
  auto const& second = app->journal[1].event;
  CHECK(first.id() != second.id());
  auto const origin = CheckAuthoredEventOrigin(first, supply);
  CHECK(CheckAuthoredEventOrigin(second, supply) == origin);
  CHECK(app->TryReplayFromBase());
  CHECK(app->view == view && app->account_input == "from-supply@example.test");
  CHECK(supply.state == authored_layers);
  std::cout << "PASS embedded SharedEditor supply and cold LOCAL restore\n";
}

int main(int argc, char** argv) {
  EnableNoninteractiveCrt();
  gui::EnsureUiRegistration();
  gui::ConfigurePortableFactories();
  if (argc == 2 && std::string_view{argv[1]} == "--load-only") {
    TestEmbeddedUiLoadOnly();
    return 0;
  }
  if (argc != 1) return 2;
  ae::RamDomainStorage backing;
  gui::BuildUiBacking(backing);
  ae::Domain domain{backing};
  auto root = LoadApplication<gui::EditorUi>(domain, gui::RootId());
  root->SetImmediateEventCompaction(true);
  CHECK(root->presenter && root->layout_state && root->device_state);
  CHECK(root->presenter->window.id() == gui::RootId());
  CHECK(root->deployment->accounts_uid=="961699f8-680d-4fa0-88fc-9e7ddff7e2ac");
  CHECK(root->deployment->provider_uid=="a1ea11f9-68b5-4524-adbb-34ff05e595cb");
  VerifyNativeAssociations(*root);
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
  root->Action(gui::kJoin);CHECK(joins==0&&root->join_request==1);
  root->SubmitPrivateJoin("host-id");CHECK(joins==1);
  view.in_room = true; view.text = "A\xF0\x9F\x98\x80\nB"; view.revision = 42;
  view.can_undo = true; view.can_redo = true;
  view.carets = {{"remote-a", "Alice", 0, 2}, {"remote-b", "Boris", 2, 3}};
  root->Accept(view);
  auto document = *std::find_if(root->texts.begin(), root->texts.end(), [](auto const& text) { return text->role == gui::kDocument; });
  CHECK(document->document.carets == view.carets && document->text == view.text);
  proxy.Invoke(gui::RootId(), &gui::EditorUi::ReplaceText, std::uint64_t{42}, std::string{"local input"}, std::uint64_t{7});
  proxy.Invoke(gui::RootId(), &gui::EditorUi::MoveCaret, std::uint64_t{42}, std::uint64_t{2}, std::uint64_t{4});
  proxy.Invoke(gui::RootId(), &gui::EditorUi::Action, gui::kUndo);
  proxy.Invoke(gui::RootId(), &gui::EditorUi::Action, gui::kRedo);
  CHECK(edits == 0 && moves == 0 && undos == 0 && redos == 0 && work.size() == 4);
  auto const before_input = root->Generation();
  work[0](domain);
  work[1](domain);
  CHECK(root->Generation() == before_input);
  work[2](domain);
  work[3](domain);
  work.clear();
  CHECK(edits == 1 && moves == 1 && undos == 1 && redos == 1);
  CHECK(root->view.text == view.text); // Only authoritative publication changes the projection.
  auto pending_view = view;
  pending_view.can_undo = pending_view.can_redo = false;
  root->Accept(pending_view);
  root->Action(gui::kUndo);
  root->Action(gui::kRedo);
  CHECK(undos == 2 && redos == 2); // Native keyboard intents can precede the acknowledgment.
  root->Accept(view);
  unsigned authentications{};
  auto google = std::find_if(root->buttons.begin(), root->buttons.end(), [](auto const& button) {
    return button->action == gui::kGoogleLogin;
  });
  CHECK(google != root->buttons.end());
  CHECK((*google)->visible() && (*google)->enabled());
  CHECK((*google)->label->Resolve(0) == "Sign in with Google");
  std::vector<bool> google_requests;
  root->google_login = [&](bool link) { google_requests.push_back(link); };
  (*google)->QueueClickFromUi(proxy);
  work.front()(domain);work.clear();CHECK(google_requests == std::vector<bool>{false});
  std::string const secret="transient-password-never-published";
  root->authenticate=[&](bool create,std::string email,std::string password){CHECK(!create&&email=="alice@example.test"&&password==secret);++authentications;};
  auto text_for = [&](unsigned role) {
    auto found = std::find_if(root->texts.begin(), root->texts.end(), [&](auto const& text) {
      return text->role == role;
    });
    CHECK(found != root->texts.end());
    return *found;
  };
  auto const email_input = text_for(gui::kEmail);
  auto const email_label = text_for(gui::kEmailLabel);
  auto const status = text_for(gui::kStatus);
  root->EditAccount("alice@example.test");root->Action(gui::kLogin);
  CHECK(email_input->visible && email_input->text == "alice@example.test");
  CHECK(authentications==0&&root->credential_request==1);
  proxy.Invoke(gui::RootId(),&gui::EditorUi::SubmitCredentials,gui::kLogin,secret);
  CHECK(authentications==0&&work.size()==1);work.front()(domain);work.clear();CHECK(authentications==1);
  unsigned invites{};root->invite_user=[&](std::string email){CHECK(email=="boris@example.test");++invites;};
  (*google)->QueueClickFromUi(proxy);
  view.signed_in=true;
  view.can_invite=true;
  view.account_email="alice@example.test";
  root->Accept(view);auto credential_sequence=root->credential_request;
  CHECK(email_input->visible && email_input->text.empty());
  CHECK(email_label->text == "Invitee email" && email_input->accessible_label == email_label->text);
  CHECK(status->text.find("Signed in as alice@example.test") != std::string::npos);
  work.front()(domain);work.clear();CHECK(google_requests == std::vector<bool>{false});
  CHECK((*google)->visible() && (*google)->label->Resolve(0) == "Link Google account");
  auto const account_layout = root->layout_state->EffectiveRoot().children.at(2);
  CHECK(std::any_of(account_layout.children.begin(), account_layout.children.end(), [](auto const& row) {
    return row.children.size() == 1 && row.children.front().control_id == gui::kGoogleLogin;
  }));
  (*google)->QueueClickFromUi(proxy);
  work.front()(domain);work.clear();CHECK((google_requests == std::vector<bool>{false, true}));
  root->EditAccount("boris@example.test");
  CHECK(email_input->text == "boris@example.test");
  CHECK(status->text.find("Signed in as alice@example.test") != std::string::npos);
  CHECK(status->text.find("boris@example.test") == std::string::npos);
  root->Action(gui::kInviteUser);CHECK(invites==1&&root->credential_request==credential_sequence);
  auto waiting_guest = view;
  waiting_guest.in_room = false;
  waiting_guest.can_invite = false;
  root->Accept(waiting_guest);
  CHECK(!email_input->visible && !email_label->visible);
  CHECK(status->text.find("Signed in as alice@example.test") != std::string::npos);
  waiting_guest.in_room = true;
  root->Accept(waiting_guest);
  CHECK(!email_input->visible && !email_label->visible);
  view.signed_in=false;
  view.can_invite=false;
  view.account_email.clear();
  root->Accept(view);
  CHECK(email_input->visible && email_label->visible && email_input->text.empty());
  CHECK((*google)->label->Resolve(0) == "Sign in with Google");
  auto login_error = view;
  login_error.account_status = "Google browser helper is not configured";
  root->Accept(login_error);
  CHECK(status->text == "Ready | Google browser helper is not configured");
  root->Accept(view);
  unsigned notifications{};
  root->BindMaterializedChangeNotifier(&notifications, [](void* opaque, Node&) { ++*static_cast<unsigned*>(opaque); });
  root->Accept(view);CHECK(notifications == 0);
  view.carets[0].end = 4;root->Accept(view);CHECK(notifications > 0);
  root->ClearMaterializedChangeNotifier();
  CHECK(document->document.carets[0].end == 4);
  std::string const invitation="host#private-invitation-never-published";
  auto private_view=view;private_view.invite=invitation;root->Accept(std::move(private_view));
  CHECK(root->invitation_ready&&root->view.invite.empty());
  ByteSink first;SerializeInitialPublication(*root, first);
  CHECK(std::search(first.bytes.begin(),first.bytes.end(),secret.begin(),secret.end())==first.bytes.end());
  CHECK(std::search(first.bytes.begin(),first.bytes.end(),invitation.begin(),invitation.end())==first.bytes.end());
  {
    ApplicationUiSession ui_session{first.bytes, nullptr, proxy};
    auto const& mirror = static_cast<gui::EditorUi const&>(ui_session.root());
    CHECK(&mirror != &*root && mirror.view == root->view);
    CHECK(!mirror.edit && !mirror.caret && !mirror.undo && !mirror.redo && !mirror.join && !mirror.authenticate&&!mirror.google_login);
    CHECK(mirror.texts.back()->owner.id() == gui::RootId()&&mirror.invitation_ready&&mirror.view.invite.empty());
    CHECK(mirror.presenter->presentation_loaded);
    // Another native publication replays deterministically into an independent mirror.
    view.text = "remote update";view.revision = 43;root->Accept(view);
    ByteSink incremental;SerializeStructuralNodePublication(*root, incremental, PublicationObjectSource::CanonicalGraph);
    ui_session.ApplyStructural(incremental.bytes);
    CHECK(mirror.view == view && edits == 1 && moves == 1 && undos == 2 && redos == 2);
    std::vector<std::uint8_t> checkpoint;CHECK(InitialCheckpointFromStructuralRoot(incremental.bytes,gui::RootId(),checkpoint));
    ApplicationUiSession cold_checkpoint{checkpoint,nullptr,proxy,nullptr,false};
    CHECK(static_cast<gui::EditorUi const&>(cold_checkpoint.root()).view==view);
  }
  std::vector<ui::UiLayoutMeasurement> measurements;
  for (auto id : {gui::kUid, gui::kInvite, gui::kJoin, gui::kUndo, gui::kRedo, gui::kDocument, gui::kStatus,gui::kEmail,gui::kPassword,gui::kLogin,gui::kRegister,gui::kLogout,gui::kInviteUser,gui::kShareInvite,gui::kEmailLabel,gui::kPasswordLabel}) measurements.push_back({id, 20, 24, 80, 28});
  measurements.push_back({gui::kGoogleLogin,20,24,180,28});
  auto layout = ui::ComputeUiConstraintLayout(root->layout_state->EffectiveRoot(), 393, 500, measurements);
  CHECK(layout.valid&&!layout.overflow_x);
  for(auto required:{gui::kDocument,gui::kEmail,gui::kPassword,gui::kGoogleLogin,gui::kJoin,gui::kUndo,gui::kRedo})CHECK(std::any_of(layout.controls.begin(),layout.controls.end(),[&](auto const& rect){return rect.control_id==required;}));
  TestEmbeddedUiLoadOnly();
  auto locale=std::find_if(root->choices.begin(),root->choices.end(),[](auto const& choice){return choice->role==gui::kLocale;});
  CHECK(locale!=root->choices.end());
  auto native_release=editor::BuildEditorRelease(0,APPTRAVERSE_EDITOR_TEST_ASSETS);
  std::vector<std::uint8_t> native;CHECK(SerializeNativeStorage(native_release,native));
  editor::ReleaseDefinition::ptr definition;CHECK(editor::AdoptEditorReleaseSupply(backing,domain,native,definition));
  ae::RamDomainStorage language=editor::BuildEditorLocale("en");ae::Domain language_domain{language};
  auto strings=editor::ReleaseLocalization::ptr::Declare(ae::CreateWith{language_domain}.with_id(editor::EditorLocaleId("en"))).Load();CHECK(strings);
  editor::EditorUpdateView update;update.ready=true;update.locale="en";update.desired_locale="en";
  update.available_locales={"en","ru"};update.installed_locales={"en"};update.available_releases={0,1,2};update.text=strings->text;
  std::vector<std::pair<unsigned,std::string>> actions;root->update_action=[&](unsigned action,std::string value){actions.emplace_back(action,std::move(value));};
  root->AcceptUpdate(update,definition);CHECK((*locale)->values==update.available_locales);
  CHECK(!(*locale)->journal.empty());
  CheckAuthoredEventOrigin((*locale)->journal.back().event, backing);
  {
    auto signed_in = view;
    signed_in.signed_in = true;
    signed_in.can_invite = true;
    signed_in.account_email = "alice@example.test";
    root->Accept(signed_in);
    for (auto const& [code, caption] : {std::pair{"ru", "Email приглашённого"},
                                       std::pair{"de", "E-Mail des Gasts"}}) {
      auto localized = update;
      localized.locale = code;
      ae::RamDomainStorage localized_storage = editor::BuildEditorLocale(code);
      ae::Domain localized_domain{localized_storage};
      auto translations = editor::ReleaseLocalization::ptr::Declare(
          ae::CreateWith{localized_domain}.with_id(editor::EditorLocaleId(code))).Load();
      CHECK(translations);
      localized.text = translations->text;
      root->AcceptUpdate(std::move(localized), definition);
      CHECK(!(*locale)->label->journal.empty());
      CheckAuthoredEventOrigin((*locale)->label->journal.back().event, backing);
      CHECK(email_label->text == caption && email_input->accessible_label == email_label->text);
      CHECK(status->text.find("alice@example.test") != std::string::npos);
    }
    root->Accept(view);
    root->AcceptUpdate(update, definition);
  }
  auto row=(*locale)->rows.at(1).id();proxy.Invoke((*locale).id(),&ui::UiListContainer::SubmitListRowSelectionChangedById,row);
  work.front()(domain);work.clear();CHECK(root->locale_input=="ru"&&root->update.locale=="en"&&actions.back()==(std::pair{gui::kUseLocale,std::string{"ru"}}));
  auto later=editor::BuildEditorRelease(1,APPTRAVERSE_EDITOR_TEST_ASSETS);CHECK(SerializeNativeStorage(later,native));CHECK(editor::AdoptEditorReleaseSupply(backing,domain,native,definition));
  update.installed_release=1;update.available_locales.push_back("de");update.desired_locale="ru";root->AcceptUpdate(update,definition);
  CHECK((*locale)->values.size()==3&&(*locale)->values.back()=="de"&&root->view.text=="remote update");
  later=editor::BuildEditorRelease(2,APPTRAVERSE_EDITOR_TEST_ASSETS);CHECK(SerializeNativeStorage(later,native));CHECK(editor::AdoptEditorReleaseSupply(backing,domain,native,definition));
  update.installed_release=2;update.executable=1;root->AcceptUpdate(update,definition);
  CHECK(root->logo->active&&root->logo->control.id()==editor::kEditorImageControlId);
  CHECK(root->logo->control->image.id()==definition->app_icon.id()&&root->view.text=="remote update");
  std::vector<ui::UiLayoutMeasurement> desktop_measurements;
  for(unsigned id=gui::kUid;id<=gui::kGoogleLogin;++id)desktop_measurements.push_back({id,20,24,80,28});
  auto desktop=ui::ComputeUiConstraintLayout(root->layout_state->EffectiveRoot(),900,620,desktop_measurements);
  CHECK(desktop.valid);
  auto document_rect=std::find_if(desktop.controls.begin(),desktop.controls.end(),[](auto const& rect){return rect.control_id==gui::kDocument;});
  auto locale_rect=std::find_if(desktop.controls.begin(),desktop.controls.end(),[](auto const& rect){return rect.control_id==gui::kLocale;});
  CHECK(document_rect!=desktop.controls.end()&&locale_rect!=desktop.controls.end());
  CHECK(document_rect->y>=0&&document_rect->y+document_rect->height<=620);
  CHECK(locale_rect->y>=document_rect->y+document_rect->height);
  {
    ae::RamDomainStorage user,base;gui::BuildUiBacking(base);
    OverlayDomainStorage overlay{user,base,CollectStoredObjectIds(base)};ae::Domain model{overlay};
    auto app=LoadApplication<gui::EditorUi>(model,gui::RootId());
    auto release=editor::BuildEditorRelease(0,APPTRAVERSE_EDITOR_TEST_ASSETS);editor::ReleaseDefinition::ptr supplied;
    std::vector<std::uint8_t> bytes;CHECK(SerializeNativeStorage(release,bytes)&&editor::AdoptEditorReleaseSupply(base,model,bytes,supplied));
    auto prefs = gui::EditorUiUserRoot::ptr::Create(
        ae::CreateWith{model}.with_id(gui::UiUserRootId()));
    InitializeRuntimeNode(*prefs);
    auto clone=editor::CloneEditorControlPrefab(model);CHECK(clone.is_valid());prefs->Adopt(clone);app->AcceptControlClone(clone);
    app->edit_prefab_label=[&](std::string label){prefs->SetLabel(std::move(label));app->AcceptControlClone(prefs->control);};
    std::vector<ModelObjectProxy::ModelWork> queued;ModelObjectProxy native{[&](auto task){queued.push_back(std::move(task));}};
    native.Invoke(app.id(),&gui::EditorUi::EditPrefabLabel,std::string{"USER label \xF0\x9F\x8C\x8D"});queued.front()(model);
    CHECK(clone->label=="USER label \xF0\x9F\x8C\x8D"&&clone->badge.empty());
    CHECK(prefs->journal.size() == 2);
    auto const& adoption = prefs->journal[0].event;
    auto const& label = prefs->journal[1].event;
    CHECK(adoption.id() != label.id());
    auto const user_event_origin = CheckAuthoredEventOrigin(adoption, base);
    CHECK(CheckAuthoredEventOrigin(label, base) == user_event_origin);
    prefs->SetImmediateEventCompaction(true);
    ae::RamDomainStorage own;CHECK(gui::SaveEditorUiUser(*prefs,user,own));
    CHECK(own.state.contains(gui::UiUserRootId())&&own.state.contains(clone.id()));
    CHECK(!own.state.contains(gui::RootId())&&!own.state.contains(editor::kEditorControlPrefabId));
    CHECK(!own.state.contains(user_event_origin));
    std::vector<std::uint8_t> portable;CHECK(SerializeUserStorage(own,portable));

    ae::RamDomainStorage restored, latest, originating_local, receiving_local;
    CHECK(DeserializeUserStorage(restored, portable));
    gui::BuildUiBacking(latest);
    ui::UiWindowEnvironment const original{gui::RootId(), "original-display", 96, 96,
        {30, 45, 720, 540}};
    ui::UiWindowEnvironment const destination{gui::RootId(), "receiving-display", 144, 144,
        {-25, 16, 610, 488}};
    ui::UiAppearancePreferences const receiving_appearance{ui::UiThemeMode::kDark, true};
    auto const original_bytes = SaveDeviceProfile(latest, original, {ui::UiThemeMode::kLight, false});
    auto const destination_bytes = SaveDeviceProfile(latest, destination, receiving_appearance);
    CHECK(DeserializeUserStorage(originating_local, original_bytes));
    CHECK(DeserializeUserStorage(receiving_local, destination_bytes));
    auto const local_roots = CollectClientLocalRoots(latest);
    for (auto const& [id, layers] : originating_local.state) CHECK(!restored.state.contains(id));
    for (auto const& [id, layers] : receiving_local.state) CHECK(!restored.state.contains(id));
    ClientLocalDomainStorage cold_routed{restored, receiving_local, latest, local_roots};
    OverlayDomainStorage cold_overlay{cold_routed, latest};
    ae::Domain cold{cold_overlay};
    auto cold_app=LoadApplication<gui::EditorUi>(cold,gui::RootId());
    cold_app->device_state.Load();
    auto const* restored_placement = cold_app->device_state->PlacementFor(gui::RootId());
    CHECK(restored_placement && restored_placement->frame_dip == destination.frame_dip);
    CHECK(restored_placement->preferred_monitor == destination.monitor_key);
    CHECK(cold_app->device_state->appearance == receiving_appearance);
    auto r2=editor::BuildEditorRelease(2,APPTRAVERSE_EDITOR_TEST_ASSETS);CHECK(SerializeNativeStorage(r2,bytes));editor::ReleaseDefinition::ptr cold_release;
    CHECK(editor::AdoptEditorReleaseSupply(latest,cold,bytes,cold_release));
    auto cold_prefs=LoadApplication<gui::EditorUiUserRoot>(cold,gui::UiUserRootId());
    CHECK(editor::UpgradeEditorControlClone(cold,*cold_prefs->control));cold_app->AcceptControlClone(cold_prefs->control);
    CHECK(cold_app->control_clone->label=="USER label \xF0\x9F\x8C\x8D"&&cold_app->control_clone->badge=="S1 / R2");
    ByteSink publication;SerializeInitialPublication(*cold_app,publication);ApplicationUiSession projection{publication.bytes,nullptr,native,nullptr,false};
    auto const& projected=static_cast<gui::EditorUi const&>(projection.root());
    auto badge=std::find_if(projected.texts.begin(),projected.texts.end(),[](auto const& text){return text->role==gui::kPrefabBadge;});
    CHECK(badge!=projected.texts.end()&&(*badge)->visible&&(*badge)->text=="Prefab: S1 / R2");
    auto r1=editor::BuildEditorRelease(1,APPTRAVERSE_EDITOR_TEST_ASSETS);CHECK(SerializeNativeStorage(r1,bytes)&&editor::AdoptEditorReleaseSupply(latest,cold,bytes,cold_release));
    CHECK(editor::UpgradeEditorControlClone(cold,*cold_prefs->control));cold_app->AcceptControlClone(cold_prefs->control);
    CHECK(cold_app->control_clone->label=="USER label \xF0\x9F\x8C\x8D"&&cold_app->control_clone->badge.empty());
  }
  std::cout << "Editor UI PASS: queued proxy Events, authoritative text, named scalar carets, isolated mirror, replay, native constraint slots\n";
}
