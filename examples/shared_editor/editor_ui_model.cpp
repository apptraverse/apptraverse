#include "editor_ui_model.h"
#include <cstdlib>
#include <optional>
#include "apptraverse/distilled_domain_export.h"
#ifdef APPTRAVERSE_EDITOR_UI_PRODUCER
#include "apptraverse/distill.h"
#endif
#include "apptraverse/object_serialization.h"
#include "apptraverse/ui/ui_presented_window_composition.h"

namespace apptraverse::example::shared_editor::gui {
APPTRAVERSE_REGISTER(EditorUi);
APPTRAVERSE_REGISTER(EditorText);
APPTRAVERSE_REGISTER(EditorButton);
APPTRAVERSE_REGISTER(EditorUiEvent);
namespace {
std::optional<UiFactories> factories;
EditorUiEvent::ptr Make(EditorUi& root, UiAction action) {
  auto event = EditorUiEvent::ptr::Create(ae::CreateWith{*root.domain});
  event->action = action;
  return event;
}
}
void EnsureUiRegistration() {
  EnsureObjectRegistration();
  ui::EnsureUiControlRegistration();
  (void)&g_apptraverse_registrar_EditorUi;
  (void)&g_apptraverse_registrar_EditorText;
  (void)&g_apptraverse_registrar_EditorButton;
  (void)&g_apptraverse_registrar_EditorUiEvent;
}
void ConfigureFactories(UiFactories value) {
  if (!value.window || !value.text || !value.document || !value.button ||
      !value.prepare_device || !value.credentials) std::abort();
  factories = std::move(value);
}
void PrepareUiDevice(EditorUi& root) {
  root.device_state.Load();
  factories->prepare_device(*root.device_state);
}
void EditorText::HandleTextEdited() {
  if (role == kInvite) owner->EditInvite(text);
  if (role == kEmail) owner->EditAccount(text);
}
void EditorText::HandleTextAccepted() {
  if (role == kInvite) owner->Action(kJoin);
}
void EditorButton::HandlePushButtonClicked() { owner->Action(action); }
void EditorUi::Accept(EditorView value) {
  if (view == value) return;
  bool layout_changed=view.signed_in!=value.signed_in;
  auto event = Make(*this, UiAction::View);
  event->view = std::move(value);
  Commit(event);
  if(layout_changed)SyncAccountLayout();
}
void EditorUi::SyncAccountLayout(){
  auto root=layout_state->definition->root;
  auto& account=root.children.at(2).children;
  if(view.signed_in){account.erase(account.begin()+1,account.begin()+3);}
  else account.erase(account.begin()+3);
  layout_state->SetOverride(std::move(root));
}
void EditorUi::EditInvite(std::string value) {
  auto event = Make(*this, UiAction::Invite);
  event->text = std::move(value);
  Commit(event);
}
void EditorUi::EditAccount(std::string value) {
  auto event = Make(*this, UiAction::AccountInput);
  event->text = std::move(value); Commit(event);
}
void EditorUi::SubmitCredentials(unsigned mode, std::string password) {
  auto event = Make(*this, UiAction::Authenticate);
  event->text = account_input; event->command = mode; Commit(event);
  // A password is a runtime command argument, never an Event/member payload.
  if (mode == kInviteUser) invite_user(account_input);
  else authenticate(mode == kRegister, account_input, std::move(password));
}
void EditorUi::ReplaceText(std::uint64_t revision, std::string value, std::uint64_t sequence) {
  auto event = Make(*this, UiAction::Edit);
  event->revision = revision;
  event->text = value;
  event->start = sequence;
  Commit(event);
  if (view.in_room) edit(revision, std::move(value), sequence);
}
void EditorUi::MoveCaret(std::uint64_t revision, std::uint64_t start,
                         std::uint64_t end) {
  auto event = Make(*this, UiAction::Caret);
  event->revision = revision;
  event->start = start;
  event->end = end;
  Commit(event);
  if (view.in_room) caret(revision, start, end);
}
void EditorUi::Action(unsigned action) {
  auto event = Make(*this, UiAction::Command);
  event->command = action;
  Commit(event);
  if (action == kJoin && view.ready && !view.in_room) join(invite);
  if (action == kUndo && view.can_undo) undo();
  if (action == kRedo && view.can_redo) redo();
  if (action == kLogout && view.signed_in) sign_out();
}
void EditorUi::Apply(EditorUiEvent const& event) {
  if (event.action == UiAction::View) view = event.view;
  if (event.action == UiAction::Invite) invite = event.text;
  if (event.action == UiAction::AccountInput) account_input = event.text;
  if (event.action == UiAction::Command &&
      (event.command == kLogin || event.command == kRegister || event.command == kInviteUser)) {
    credential_mode = event.command; ++credential_request;
  }
  Refresh();
  NoteMaterializedChange();
}
void EditorUi::Refresh() {
  for (auto const& text : texts) {
    if (text->role == kDocument) text->document = view;
    if (text->role == kPassword) {
      text->document = view;
      text->credential_request = credential_request;
      text->credential_mode = credential_mode;
    }
    auto value = text->role == kUid ? view.local_uid
               : text->role == kInvite ? invite
               : text->role == kDocument ? view.text
               : text->role == kEmail ? account_input
               : text->role == kPassword ? std::string{}
               : text->role == kEmailLabel ? std::string{"Email"}
               : text->role == kPasswordLabel ? std::string{"Password"}
               : text->role == kShareInvite ? view.invite
               : view.status + (view.account_status.empty() ? "" : " | " + view.account_status);
    auto enabled = text->role == kDocument ? view.in_room : true;
    auto readonly = text->role == kUid || text->role == kStatus || text->role == kShareInvite ||
                    (text->role == kInvite && view.in_room);
    bool shown=!(view.signed_in&&(text->role==kPassword||text->role==kPasswordLabel));
    text->Materialize(std::move(value), {}, enabled, shown, readonly);
  }
  for (auto const& button : buttons) {
    button->shown=((button->action!=kLogin&&button->action!=kRegister)||!view.signed_in)&&
                  ((button->action!=kLogout&&button->action!=kInviteUser)||view.signed_in);
    auto enabled = button->action == kUndo ? view.can_undo
                   : button->action == kRedo ? view.can_redo
                   : button->action == kLogin || button->action == kRegister ? !view.account_busy
                   : button->action == kLogout ? view.signed_in && !view.account_busy
                   : button->action == kInviteUser ? view.signed_in && view.in_room && !view.account_busy
                   : view.ready && !view.in_room;
    button->MaterializeEnabled(enabled);
  }
}
#ifdef APPTRAVERSE_EDITOR_UI_PRODUCER
void BuildUiBacking(ae::RamDomainStorage& backing) {
  EnsureUiRegistration();
  if (!factories) std::abort();
  ae::Domain domain{backing};
  ae::Domain::ObjectIdSequence ids{domain, ae::ObjId{19501}, ae::ObjId{21999}};
  auto root = EditorUi::ptr::Create(ae::CreateWith{domain}.with_id(RootId()));
  auto window = factories->window(domain);
  auto string = [&](char const* caption) {
    auto result = ui::UiLocalizationString::ptr::Create(ae::CreateWith{domain});
    auto text = ui::UiString::ptr::Create(ae::CreateWith{domain});
    text->utf8 = caption;
    result->strings = {text};
    return result;
  };
  auto locale = ui::UiLocaleSettings::ptr::Create(ae::CreateWith{domain});
  locale->BootstrapLanguageIndex(0);
  auto definition = ui::UiLayoutDefinition::ptr::Create(ae::CreateWith{domain});
  definition->SetObjectScope({{}, {}, true});
  auto leaf = [](unsigned id, double grow = 0, double width = 0, double height = 0) {
    ui::UiLayoutNode node;
    node.control_id = id; node.grow = grow;
    node.min_width = width; node.min_height = height;
    return node;
  };
  ui::UiLayoutNode toolbar;
  toolbar.flow = ui::UiLayoutFlow::kVertical;
  toolbar.gap = 8;
  auto row=[&](std::vector<ui::UiLayoutNode> children){
    ui::UiLayoutNode node;node.flow=ui::UiLayoutFlow::kHorizontal;node.gap=8;node.children=std::move(children);return node;
  };
  toolbar.children = {row({leaf(kInvite,1,120),leaf(kJoin)}),row({leaf(kUndo),leaf(kRedo)})};
  ui::UiLayoutNode account;
  account.flow = ui::UiLayoutFlow::kVertical;
  account.gap = 8;
  account.children = {row({leaf(kEmailLabel),leaf(kEmail,1,120)}),row({leaf(kPasswordLabel),leaf(kPassword,1,120)}),
                      row({leaf(kLogin),leaf(kRegister)}),row({leaf(kLogout),leaf(kInviteUser)})};
  definition->root.flow = ui::UiLayoutFlow::kVertical;
  definition->root.gap = 8;
  definition->root.padding = 12;
  definition->root.children = {leaf(kUid),leaf(kStatus,0,0,24),account,toolbar,leaf(kShareInvite),leaf(kDocument,1,220,160)};
  auto layout = ui::UiLayoutState::ptr::Create(ae::CreateWith{domain});
  auto initial_layout=definition->root;
  initial_layout.children[2].children.erase(initial_layout.children[2].children.begin()+3);
  layout->Bootstrap(definition,true,std::move(initial_layout));
  auto device = ui::UiDeviceState::ptr::Create(ae::CreateWith{domain});
  device->Bootstrap({}, {});
  ui::ComposePresentedWindow(root, window, string("SharedNode Editor"), locale, layout, device);
  root->BootstrapFrame(0, 0, 900, 620);
  for (auto role : {kUid, kInvite, kDocument, kStatus, kEmail, kPassword, kShareInvite, kEmailLabel, kPasswordLabel}) {
    auto text = EditorText::ptr::Create(ae::CreateWith{domain});
    text->owner = root;
    text->role = role;
    text->kind = role == kDocument ? ui::UiTextControlKind::kMultiline
                 : (role == kInvite || role == kUid || role == kEmail || role == kPassword || role == kShareInvite) ? ui::UiTextControlKind::kEdit
                                   : ui::UiTextControlKind::kLabel;
    text->accessible_label = role == kDocument ? "Shared document"
                             : role == kInvite ? "Host ID"
                             : role == kEmail ? "Account email"
                             : role == kPassword ? "Account password"
                             : role == kShareInvite ? "Account invitation"
                             : role == kUid ? "My Aether ID" : "Editor status";
    root->texts.push_back(text);
    auto presenter = (role == kDocument ? factories->document : role == kPassword ? factories->credentials : factories->text)(domain);
    presenter->control = text;
    presenter->window_presenter = window;
    presenter->control_id = role;
    root->presenters.push_back(presenter);
  }
  for (auto action : {kJoin, kUndo, kRedo, kLogin, kRegister, kLogout, kInviteUser}) {
    auto button = EditorButton::ptr::Create(ae::CreateWith{domain});
    button->owner = root;
    button->action = action;
    button->label = string(action == kJoin ? "Join" : action == kUndo ? "Undo" : action == kRedo ? "Redo"
                          : action == kLogin ? "Sign in" : action == kRegister ? "Register" : action == kLogout ? "Sign out" : "Create invite");
    button->BootstrapSetEnabled(false);
    root->buttons.push_back(button);
    auto presenter = factories->button(domain);
    presenter->button = button;
    presenter->window_presenter = window;
    presenter->control_id = action;
    root->presenters.push_back(presenter);
  }
  root->Refresh();
  FinalizeDistilledGraph(*root);
  StabilizeDistilledPersistentSnapshot(*root);
  SaveDistilledRoot(*root);
}
int ExportUiSupply(std::filesystem::path const& path) {
  std::error_code error;
  if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path(), error);
  if (error) return 1;
  ae::RamDomainStorage backing;
  BuildUiBacking(backing);
  auto objects = CollectStoredObjectIds(backing);
  std::vector<ae::ObjId> constants;
  for (auto id : objects) if (backing.IsConstantObject(id)) constants.push_back(id);
  return WriteEmbeddedDistilledSupplyHeader(path, "shared_editor_ui",
      "APPTRAVERSE_SHARED_EDITOR_UI_SUPPLY_H_", RootId(), constants, backing, objects) ? 0 : 1;
}
#endif
} // namespace apptraverse::example::shared_editor::gui
