#include "editor_ui_model.h"
#include "android/native/editor_input_audit.h"
#include "editor_ui_user.h"
#include <cstdlib>
#include <optional>
#include <algorithm>
#include "apptraverse/distilled_domain_export.h"
#ifdef APPTRAVERSE_EDITOR_UI_PRODUCER
#include "apptraverse/distill.h"
#endif
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/ui/ui_presented_window_composition.h"
#include "apptraverse/runtime_node.h"

namespace apptraverse::example::shared_editor::gui {
APPTRAVERSE_REGISTER(EditorUi);
APPTRAVERSE_REGISTER(EditorText);
APPTRAVERSE_REGISTER(EditorButton);
APPTRAVERSE_REGISTER(EditorUiEvent);
APPTRAVERSE_REGISTER(CrashUiLogicEvent);
APPTRAVERSE_REGISTER(EditorLogoPresenter);
APPTRAVERSE_REGISTER(EditorChoice);
APPTRAVERSE_REGISTER(EditorChoiceEvent);
namespace {
std::optional<UiFactories> factories;
constexpr ae::ObjId kEditorUiEventPrefabsId{0x7e220001};
class EditorUiEventPrefabs final : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::shared_editor::gui::EditorUiEventPrefabs",
      EditorUiEventPrefabs, ae::Obj, 0)
 protected:
  EditorUiEventPrefabs() = default;
 public:
  explicit EditorUiEventPrefabs(ae::ObjProp prop) : Obj{prop} {}
  EditorUiEvent::ptr editor;
  EditorChoiceEvent::ptr choice;
  ui::SetUiLocalizationSlotUtf8Event::ptr localization;
  CrashUiLogicEvent::ptr ui_logic_fault;
  AE_OBJECT_REFLECT(AE_MMBR(editor), AE_MMBR(choice), AE_MMBR(localization),
                    AE_MMBR(ui_logic_fault))
  template<class D> void Load(ae::Version<0>, D& d) {
    d(base_, editor, choice, localization, ui_logic_fault);
  }
  template<class D> void Save(ae::Version<0>, D& d) const {
    d(base_, editor, choice, localization, ui_logic_fault);
  }
};
APPTRAVERSE_REGISTER(EditorUiEventPrefabs);

EditorUiEventPrefabs::ptr UiEventPrefabs(ae::Domain& domain) {
  return detail::LoadUiEventPrefabs<EditorUiEventPrefabs>(
      domain, kEditorUiEventPrefabsId);
}

EditorUiEvent::ptr Make(EditorUi& root, UiAction action) {
  auto prefabs = UiEventPrefabs(*root.domain);
  auto event = detail::InstantiateUiEventPrefab(*root.domain, prefabs->editor);
  event->action = action;
  return event;
}

ui::SetUiLocalizationSlotUtf8Event::ptr MakeLocalizationEvent(ae::Domain& domain) {
  auto prefabs = UiEventPrefabs(domain);
  return detail::InstantiateUiEventPrefab(domain, prefabs->localization);
}

#ifdef APPTRAVERSE_EDITOR_UI_PRODUCER
template<class T>
typename T::ptr AuthorUiEventPrefab(ae::Domain& domain, ae::ObjId id,
                                   ae::ObjId owner) {
  auto event = T::ptr::Create(ae::CreateWith{domain}.with_id(id));
  event->SetObjectScope({id, owner, true});
  event.SetFlags(event.flags() | ae::ObjFlags::kUnloadedByDefault);
  return event;
}

void AuthorUiEventPrefabs(ae::Domain& domain) {
  auto prefabs = EditorUiEventPrefabs::ptr::Create(
      ae::CreateWith{domain}.with_id(kEditorUiEventPrefabsId));
  prefabs->SetObjectScope({prefabs.id(), {}, true});
  prefabs->editor = AuthorUiEventPrefab<EditorUiEvent>(
      domain, ae::ObjId{0x7e220002}, prefabs.id());
  auto& editor = *prefabs->editor;
  editor.action = UiAction::View;
  editor.view = EditorView{};
  editor.text.clear();
  editor.revision = 0;
  editor.start = 0;
  editor.end = 0;
  editor.command = 0;
  editor.update = EditorUpdateView{};
  editor.definition = {};
  editor.control_clone = {};

  prefabs->choice = AuthorUiEventPrefab<EditorChoiceEvent>(
      domain, ae::ObjId{0x7e220003}, prefabs.id());
  prefabs->choice->values.clear();
  prefabs->choice->rows.clear();
  prefabs->choice->selected = -1;

  prefabs->localization = AuthorUiEventPrefab<ui::SetUiLocalizationSlotUtf8Event>(
      domain, ae::ObjId{0x7e220004}, prefabs.id());
  prefabs->localization->slot_index = 0;
  prefabs->localization->utf8.clear();
  prefabs->ui_logic_fault = AuthorUiEventPrefab<CrashUiLogicEvent>(
      domain, kUiLogicFaultEventPrefabId, prefabs.id());
  prefabs->ui_logic_fault->width = 0;
  prefabs->ui_logic_fault->trigger_width = 0;
  SaveDistilledRoot(*prefabs);

  auto user = EditorUiUserEventPrefabs::ptr::Create(
      ae::CreateWith{domain}.with_id(kEditorUiUserEventPrefabsId));
  user->SetObjectScope({user.id(), {}, true});
  user->edit = AuthorUiEventPrefab<EditorUiUserEvent>(
      domain, ae::ObjId{0x7e220011}, user.id());
  user->edit->control = {};
  user->edit->label.clear();
  user->edit->set_label = false;
  SaveDistilledRoot(*user);
}
#endif

std::string InviteeEmailCaption(std::string const& locale) {
  if (locale == "ru") return "Email приглашённого";
  if (locale == "de") return "E-Mail des Gasts";
  return "Invitee email";
}
std::string AccountCaption(std::string const& locale, std::string const& email) {
  if (locale == "ru") return "Аккаунт " + email;
  if (locale == "de") return "Angemeldet als " + email;
  return "Signed in as " + email;
}
void SyncGoogleCaption(EditorUi& root) {
  auto button = std::find_if(root.buttons.begin(), root.buttons.end(),
                            [](auto const& item) { return item->action == kGoogleLogin; });
  // Link mode was added after the original language packs. Its captions must
  // also be available when one of those packs is active after a rollback.
  std::string caption;
  if (root.view.signed_in) {
    if (root.update.locale == "ru") caption = "Привязать аккаунт Google";
    else if (root.update.locale == "de") caption = "Google-Konto verknüpfen";
    else caption = "Link Google account";
  } else {
    caption = root.update.text.empty() ? "Sign in with Google"
                                      : root.update.text.at(UpdateGoogleSignIn);
  }
  auto& label = *(*button)->label;
  SetLocalizedCaption(label, std::move(caption));
}
}

void SetLocalizedCaption(ui::UiLocalizationString& label, std::string caption) {
  if (label.Resolve(0) == caption) return;
  auto event = MakeLocalizationEvent(*label.domain);
  event->slot_index = 0;
  event->utf8 = std::move(caption);
  label.Commit(event);
}

CrashUiLogicEvent::ptr MakeUiLogicFaultEvent(EditorUi& root, std::int32_t width) {
  auto prefabs = UiEventPrefabs(*root.domain);
  auto event = detail::InstantiateUiEventPrefab(*root.domain, prefabs->ui_logic_fault);
  event->width = width;
  event->trigger_width = width;
  return event;
}

void EnsureUiRegistration() {
  EnsureObjectRegistration();
  ui::EnsureUiControlRegistration();
  (void)&g_apptraverse_registrar_EditorUi;
  (void)&g_apptraverse_registrar_EditorText;
  (void)&g_apptraverse_registrar_EditorButton;
  (void)&g_apptraverse_registrar_EditorUiEvent;
  (void)&g_apptraverse_registrar_CrashUiLogicEvent;
  (void)&g_apptraverse_registrar_EditorLogoPresenter;
  (void)&g_apptraverse_registrar_EditorChoice;
  (void)&g_apptraverse_registrar_EditorChoiceEvent;
  (void)&g_apptraverse_registrar_EditorUiEventPrefabs;
  EnsureEditorReleaseRegistration();
  EnsureEditorUiUserRegistration();
}
void ConfigureFactories(UiFactories value) {
  if (!value.window || !value.text || !value.document || !value.button ||
      !value.prepare_device || !value.credentials || !value.logo || !value.choice) std::abort();
  factories = std::move(value);
}
void PrepareUiDevice(EditorUi& root) {
  root.device_state.Load();
  factories->prepare_device(*root.device_state);
}
void EditorText::HandleTextEdited() {
  if(role==kPrefabLabel)owner->EditPrefabLabel(text);
  if (role == kInvite) owner->EditInvite(text);
  if (role == kEmail) owner->EditAccount(text);
  if (role == kLocale || role == kRelease) owner->EditUpdateInput(role,text);
}
void EditorText::HandleTextAccepted() {
  if (role == kInvite) owner->Action(kJoin);
}
void EditorButton::QueueClickFromUi(ModelObjectProxy& proxy) const {
  if (action == kGoogleLogin) {
    proxy.Invoke(owner.id(), &EditorUi::SubmitGoogle, owner->view.signed_in);
    return;
  }
  ui::UiPushButton::QueueClickFromUi(proxy);
}
void EditorButton::HandlePushButtonClicked() { owner->Action(action); }
void EditorChoice::SetOptions(std::vector<std::string> options,std::vector<std::string> labels,std::string selected){
  auto found=std::find(options.begin(),options.end(),selected);
  int index=found==options.end()?-1:static_cast<int>(found-options.begin());
  bool same=options==values&&rows.size()==labels.size();
  if(same)for(std::size_t i=0;i<labels.size();++i)if(rows[i]->primary_text->Resolve(0)!=labels[i])same=false;
  if(same&&selection_index==index)return;
  auto prefabs = UiEventPrefabs(*domain);
  auto event = detail::InstantiateUiEventPrefab(*domain, prefabs->choice);
  event->values = std::move(options);
  event->selected = index;
  if(same)event->rows=rows;
  else for(auto const& text:labels){
    auto row=ui::UiListRow::ptr::Create(ae::CreateWith{*domain});
    auto label=ui::UiLocalizationString::ptr::Create(ae::CreateWith{*domain});auto string=ui::UiString::ptr::Create(ae::CreateWith{*domain});
    string->utf8=text;label->strings={string};row->primary_text=label;
    InitializeRuntimeNode(*label,*owner);InitializeRuntimeNode(*row,*owner);event->rows.push_back(row);
  }
  Commit(event);
}
void EditorChoice::Apply(EditorChoiceEvent const& event){values=event.values;rows=event.rows;selection_index=event.selected;NoteMaterializedChange();}
void EditorChoice::HandleListRowSelectionChanged(std::size_t index){
  if(index>=values.size())return;
  ui::UiListContainer::HandleListRowSelectionChanged(index);
  owner->EditUpdateInput(role,values[index]);
  if(role==kLocale)owner->Action(kUseLocale);
}
void EditorUi::Accept(EditorView value) {
  bool ready=!value.invite.empty();value.invite.clear();
  if (view == value&&invitation_ready==ready) return;
  bool layout_changed=view.signed_in!=value.signed_in ||
      view.can_invite!=value.can_invite;
  auto event = Make(*this, UiAction::View);
  event->view = std::move(value);
  event->start=ready?1:0;
  event->end=event->view.can_invite?1:0;
  Commit(event);
  if (layout_changed) {
    SyncAccountLayout();
    SyncGoogleCaption(*this);
  }
}
void EditorUi::ClipboardResult(bool success){
  auto event=Make(*this,UiAction::Clipboard);
  event->text=update.text.empty()?(success?"Invitation copied":"Could not copy invitation"):
    update.text.at(success?UpdateInviteCopied:UpdateInviteCopyFailed);Commit(event);
}
void EditorUi::SyncAccountLayout(){
  auto root=layout_state->definition->root;
  if (view.signed_in) root.children.at(1).min_height = 44;
  if(!control_clone.is_valid())root.children.erase(root.children.begin()+9);
  if(!diagnostics_enabled)root.children.erase(root.children.begin()+8);
  auto& account=root.children.at(2).children;
  if(view.signed_in){
    account.erase(account.begin()+(view.can_invite ? 1 : 0),account.begin()+3);
  }
  else account.erase(account.begin()+4);
  if(!updates_enabled)root.children.erase(root.children.begin()+6,root.children.begin()+8);
  if(logo->active){
    ui::UiLayoutNode row;row.flow=ui::UiLayoutFlow::kHorizontal;row.gap=8;
    ui::UiLayoutNode image;image.control_id=kLogo;image.min_width=64;image.min_height=64;
    auto uid=root.children[0];uid.grow=1;row.children={image,uid};root.children[0]=std::move(row);
  }
  layout_state->SetOverride(std::move(root));
}
void EditorUi::EditUpdateInput(unsigned role,std::string value){
  auto event=Make(*this,UiAction::UpdateInput);event->command=role;event->text=std::move(value);Commit(event);
}
void EditorUi::AcceptUpdate(EditorUpdateView value,ReleaseDefinition::ptr definition){
  value.native_supply.clear();
  bool layout_changed=!updates_enabled||logo->active!=(definition.is_valid()&&definition->release>=2);
  std::vector<std::string> releases;for(auto release:value.available_releases)releases.push_back(std::to_string(release));
  if(update.locale.empty()&&!value.locale.empty())EditUpdateInput(kLocale,value.desired_locale.empty()?value.locale:value.desired_locale);
  if(!releases.empty()&&std::find(releases.begin(),releases.end(),release_input)==releases.end())EditUpdateInput(kRelease,releases.front());
  for(auto const& choice:choices){
    auto options=choice->role==kLocale?value.available_locales:releases;
    std::vector<std::string> labels;
    for(auto const& option:options)labels.push_back(choice->role==kLocale?(option=="en"?"English [en]":option=="ru"?"Русский [ru]":option=="de"?"Deutsch [de]":option):"R"+option);
    choice->SetOptions(std::move(options),std::move(labels),choice->role==kLocale?locale_input:release_input);
  }
  auto event=Make(*this,UiAction::Update);event->update=std::move(value);event->definition=std::move(definition);Commit(event);
  if(layout_changed)SyncAccountLayout();
  SyncGoogleCaption(*this);
  if(!update.text.empty()){
    for(auto const& choice:choices){
      auto text=update.text.at(choice->role==kLocale?UpdateLanguage:UpdateReleaseCode);
      if(choice->label->Resolve(0)!=text){auto event=MakeLocalizationEvent(*domain);event->slot_index=0;event->utf8=text;choice->label->Commit(event);}
    }
    for(auto const& button:buttons){
      unsigned slot=EditorUpdateTextCount;
      switch(button->action){
        case kJoin:slot=UpdateJoin;break;case kUndo:slot=UpdateUndo;break;case kRedo:slot=UpdateRedo;break;
        case kLogin:slot=UpdateSignIn;break;case kRegister:slot=UpdateRegister;break;case kLogout:slot=UpdateSignOut;break;
        case kInviteUser:slot=UpdateInvite;break;case kShareInvite:slot=UpdateCopyInvite;break;case kUseLocale:slot=UpdateUseLanguage;break;case kDownloadLocale:slot=UpdateDownloadLocale;break;
        case kRefreshUpdates:slot=UpdateCheck;break;case kDownloadRelease:slot=UpdateDownloadRelease;break;case kApplyRelease:slot=UpdateApplyData;break;
        case kRestartApply:slot=UpdateRestartApply;break;case kPause:slot=UpdatePause;break;case kResume:slot=UpdateResume;break;
      }
      if(slot<EditorUpdateTextCount&&button->label->Resolve(0)!=update.text.at(slot)){
        auto caption=MakeLocalizationEvent(*domain);
        caption->slot_index=0;caption->utf8=update.text.at(slot);button->label->Commit(caption);
      }
    }
  }
}
void EditorUi::EditInvite(std::string value) {
  if(value.find('#')!=std::string::npos)return;
  auto event = Make(*this, UiAction::Invite);
  event->text = std::move(value);
  Commit(event);
}
void EditorUi::SubmitPrivateJoin(std::string invitation){
  auto event=Make(*this,UiAction::Command);event->command=0;Commit(event);
  if(view.ready&&!view.in_room)join(std::move(invitation));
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
  // The document worker commits the actual text Event. A native input intent
  // has no materialized UI state until that worker publishes the new view.
  TraceEditorInput("ui-forward", revision, sequence, view.in_room);
  if (view.in_room) edit(revision, std::move(value), sequence);
}
void EditorUi::AppendNativeText(std::uint64_t revision, std::string value, std::uint64_t sequence) {
  TraceEditorInput("ui-append", revision, sequence, view.in_room);
  if (view.in_room) native_append(revision, std::move(value), sequence);
}
void EditorUi::MoveCaret(std::uint64_t revision, std::uint64_t start,
                         std::uint64_t end) {
  if (view.in_room) caret(revision, start, end);
}
void EditorUi::Action(unsigned action) {
  // Keyboard history commands can arrive ahead of the view that enables the
  // button. The document worker checks the current history in input order.
  if (action == kUndo || action == kRedo) {
    if (view.in_room) (action == kUndo ? undo : redo)();
    return;
  }
  auto event = Make(*this, UiAction::Command);
  event->command = action;
  Commit(event);
  if((action>=kCrashModel&&action<=kReplayFault)||action==kCrashDecode){diagnostic_action(action);return;}
  if (action == kLogout && view.signed_in) sign_out();
  if(action==kInviteUser&&view.can_invite&&!view.account_busy)invite_user(account_input);
  if(action>=kDownloadLocale&&action<=kRestartApply&&action!=kRelease)
    update_action(action,(action==kDownloadLocale||action==kUseLocale)?locale_input:release_input);
}
void EditorUi::SubmitGoogle(bool link) {
  // A click issued from the previous projection must not switch from login
  // to linking an existing account (or vice versa).
  if (view.account_busy || view.signed_in != link) return;
  auto event = Make(*this, UiAction::Command);
  event->command = kGoogleLogin;
  Commit(event);
  google_login(link);
}
void EditorUi::EnableDiagnostics(){auto event=Make(*this,UiAction::Diagnostic);event->command=1;Commit(event);SyncAccountLayout();}
void EditorUi::DiagnosticResult(std::string message){if(feedback==message)return;auto event=Make(*this,UiAction::Diagnostic);event->text=std::move(message);Commit(event);}
void EditorUi::AcceptControlClone(ReleaseControlPrefab::ptr clone){auto event=Make(*this,UiAction::ControlClone);event->control_clone=std::move(clone);Commit(event);SyncAccountLayout();}
void EditorUi::EditPrefabLabel(std::string label){auto event=Make(*this,UiAction::PrefabLabel);event->text=label;Commit(event);edit_prefab_label(std::move(label));}
void EditorUi::Apply(CrashUiLogicEvent const& event){
  ui_logic_fault_armed=false;
  if(event.width==event.trigger_width)std::abort();
  NoteMaterializedChange();
}
bool EditorUi::ReplayUiDiagnosticEvent(Event const& event){
  if(event.TargetClassId()!=EditorUi::kClassId||!event.CanApplyTo(*this))return false;
  ApplyEvent(event);return true;
}
void EditorUi::Apply(EditorUiEvent const& event) {
  if(event.action==UiAction::ControlClone)control_clone=event.control_clone;
  if(event.action==UiAction::Diagnostic){if(event.command==1)diagnostics_enabled=true;else feedback=event.text;}
  if (event.action == UiAction::View){
    if (view.signed_in != event.view.signed_in ||
        view.account_email != event.view.account_email ||
        view.can_invite != (event.end != 0)) {
      account_input.clear();
    }
    if (invitation_ready && event.start == 0) feedback.clear();
    view = event.view;
    view.can_invite=event.end!=0;
    invitation_ready=event.start!=0;
  }
  if(event.action==UiAction::Clipboard)feedback=event.text;
  if (event.action == UiAction::Invite) invite = event.text;
  if (event.action == UiAction::AccountInput) account_input = event.text;
  if(event.action==UiAction::UpdateInput){if(event.command==kLocale)locale_input=event.text;else if(event.command==kRelease)release_input=event.text;}
  if(event.action==UiAction::Update){
    update=event.update;release_definition=event.definition;updates_enabled=true;
    if(release_definition.is_valid())deployment=release_definition->deployment;
    logo->active=release_definition.is_valid()&&release_definition->release>=2;
    if(logo->active)logo->control=release_definition->image_control;
  }
  if (event.action == UiAction::Command &&
      (event.command == kLogin || event.command == kRegister)) {
    credential_mode = event.command; ++credential_request;
  }
  if(event.action==UiAction::Command&&event.command==kShareInvite){++copy_request;feedback.clear();}
  if(event.action==UiAction::Command&&event.command==kJoin)++join_request;
  Refresh();
  NoteMaterializedChange();
}
void EditorUi::Refresh() {
  auto const email_caption = view.signed_in
      ? InviteeEmailCaption(update.locale)
      : (update.text.empty() ? std::string{"Email"} : update.text.at(UpdateEmail));
  auto status = view.status;
  if (!view.account_status.empty()) status += " | " + view.account_status;
  if (!feedback.empty()) status += " | " + feedback;
  if (view.signed_in && !view.account_email.empty())
    status = AccountCaption(update.locale, view.account_email) + "\n" + status;
  for(auto const& choice:choices)choice->shown=updates_enabled;
  for (auto const& text : texts) {
    if (text->role == kDocument) text->document = view;
    if (text->role == kPassword) {
      text->document = view;
      text->credential_request = credential_request;
      text->credential_mode = credential_mode;
    }
    if(text->role==kInvite){text->document=view;text->credential_request=join_request;text->credential_mode=kJoin;}
    auto value = text->role == kUid ? view.local_uid
               : text->role == kInvite ? invite
               : text->role == kDocument ? view.text
               : text->role == kEmail ? account_input
               : text->role == kPassword ? std::string{}
               : text->role == kEmailLabel ? email_caption
               : text->role == kPasswordLabel ? (update.text.empty()?std::string{"Password"}:update.text.at(UpdatePassword))
               : text->role == kShareInvite ? view.invite
               : text->role == kLocale ? locale_input
               : text->role == kRelease ? release_input
               : text->role==kPrefabLabel&&control_clone.is_valid()?control_clone->label
               : text->role==kPrefabBadge&&control_clone.is_valid()?"Prefab: "+(control_clone->badge.empty()?std::string{"S0"}:control_clone->badge)
               : text->role == kUpdateStatus ? "R"+std::to_string(update.installed_release)+" / E"+std::to_string(update.executable)+" / "+update.locale+" | "+update.status
               : status;
    auto enabled = text->role == kDocument ? view.in_room : true;
    auto readonly = text->role == kUid || text->role == kStatus || text->role == kShareInvite ||
                    (text->role == kInvite && view.in_room);
    bool shown=!(view.signed_in&&(text->role==kPassword||text->role==kPasswordLabel));
    if (text->role == kEmail || text->role == kEmailLabel)
      shown = !view.signed_in || view.can_invite;
    if(text->role>=kLocale&&!updates_enabled)shown=false;
    if(text->role==kUpdateStatus)for(auto const& file:update.downloads)value+=" | "+file.label+" "+file.phase+" "+std::to_string(file.received)+"/"+std::to_string(file.total);
    readonly=readonly||text->role==kUpdateStatus;
    if(text->role==kPrefabLabel||text->role==kPrefabBadge){shown=control_clone.is_valid();readonly=text->role==kPrefabBadge;}
    text->Materialize(std::move(value), {}, enabled, shown, readonly);
    if (text->role == kEmail) text->MaterializeAccessibleLabel(email_caption);
    if(!update.text.empty()){
      unsigned label=EditorUpdateTextCount;
      if(text->role==kPassword)label=UpdatePassword;
      else if(text->role==kInvite)label=UpdateHostId;else if(text->role==kDocument)label=UpdateSharedDocument;
      else if(text->role==kRelease)label=UpdateReleaseCode;else if(text->role==kLocale)label=UpdateLanguage;
      if(label<EditorUpdateTextCount)text->MaterializeAccessibleLabel(update.text.at(label));
    }
  }
  for (auto const& button : buttons) {
    button->shown=((button->action!=kLogin&&button->action!=kRegister)||!view.signed_in)&&
                  ((button->action!=kLogout&&button->action!=kInviteUser)||view.signed_in);
    if(button->action>=kDownloadLocale&&!updates_enabled)button->shown=false;
    if(button->action>=kCrashModel)button->shown=diagnostics_enabled;
    if(button->action==kGoogleLogin)button->shown=true;
    bool downloading=std::any_of(update.downloads.begin(),update.downloads.end(),[](auto const& file){return file.phase=="queued"||file.phase=="catalog"||file.phase=="progress";});
    bool paused=std::any_of(update.downloads.begin(),update.downloads.end(),[](auto const& file){return file.phase=="paused";});
    bool offered=std::find(update.available_locales.begin(),update.available_locales.end(),locale_input)!=update.available_locales.end();
    auto enabled = button->action==kGoogleLogin?!view.account_busy
                   : button->action == kCrashModel ? view.in_room
                   : button->action>=kCrashUi ? diagnostics_enabled
                   : button->action == kUndo ? view.can_undo
                   : button->action == kRedo ? view.can_redo
                   : button->action == kLogin || button->action == kRegister ? !view.account_busy
                   : button->action == kLogout ? view.signed_in && !view.account_busy
                   : button->action == kInviteUser ? view.can_invite && !view.account_busy
                   : button->action == kShareInvite ? invitation_ready
                   : button->action == kApplyRelease ? update.candidate_ready&&update.can_switch
                   : button->action == kRestartApply ? update.candidate_ready&&!update.can_switch
                   : button->action == kPause ? downloading
                   : button->action == kResume ? paused
                   : button->action == kUseLocale||button->action==kDownloadLocale ? offered
                   : button->action >= kDownloadLocale ? update.ready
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
  root->locale_input="ru";root->release_input="1";
  root->view={};root->update={};root->updates_enabled=false;
  root->invitation_ready=false;root->copy_request=0;root->join_request=0;root->feedback.clear();
  root->diagnostics_enabled=false;
  root->invite.clear();root->account_input.clear();root->credential_request=0;root->credential_mode=0;
  root->deployment=BuildEditorDeployment(domain);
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
                      row({leaf(kLogin),leaf(kRegister)}),row({leaf(kGoogleLogin,1)}),row({leaf(kLogout),leaf(kInviteUser)})};
  ui::UiLayoutNode updates;updates.flow=ui::UiLayoutFlow::kVertical;updates.gap=8;
  updates.children={row({leaf(kLocale,1,100,78),leaf(kUseLocale)}),row({leaf(kDownloadLocale),leaf(kRefreshUpdates)}),
    row({leaf(kRelease,1,100,78),leaf(kDownloadRelease)}),row({leaf(kApplyRelease),leaf(kRestartApply)}),row({leaf(kPause),leaf(kResume)})};
  definition->root.flow = ui::UiLayoutFlow::kVertical;
  definition->root.gap = 8;
  definition->root.padding = 12;
  // Keep the primary editing surface in the initial viewport. Optional update
  // controls follow it in the common host's native overflow scroller.
  ui::UiLayoutNode diagnostics;diagnostics.flow=ui::UiLayoutFlow::kVertical;diagnostics.gap=8;
  diagnostics.children={row({leaf(kCrashModel),leaf(kCrashUi)}),row({leaf(kReplayFault),leaf(kCrashDecode)})};
  definition->root.children = {leaf(kUid),leaf(kStatus,0,0,24),account,toolbar,leaf(kShareInvite),leaf(kDocument,1,220,160),updates,leaf(kUpdateStatus,0,0,24),diagnostics,row({leaf(kPrefabLabel,1,150),leaf(kPrefabBadge)})};
  auto layout = ui::UiLayoutState::ptr::Create(ae::CreateWith{domain});
  auto initial_layout=definition->root;
  initial_layout.children.erase(initial_layout.children.begin()+9);
  initial_layout.children.erase(initial_layout.children.begin()+8);
  initial_layout.children[2].children.erase(initial_layout.children[2].children.begin()+4);
  initial_layout.children.erase(initial_layout.children.begin()+6,initial_layout.children.begin()+8);
  layout->Bootstrap(definition,true,std::move(initial_layout));
  auto device = ui::UiDeviceState::ptr::Create(ae::CreateWith{domain});
  device->Bootstrap({}, {});
  ui::ComposePresentedWindow(root, window, string("SharedNode Editor"), locale, layout, device);
  root->BootstrapFrame(0, 0, 900, 620);
  for (auto role : {kUid, kInvite, kDocument, kStatus, kEmail, kPassword, kEmailLabel, kPasswordLabel,kUpdateStatus,kPrefabLabel,kPrefabBadge}) {
    auto text = EditorText::ptr::Create(ae::CreateWith{domain});
    text->owner = root;
    text->role = role;
    text->kind = role == kDocument ? ui::UiTextControlKind::kMultiline
                 : (role == kInvite || role == kUid || role == kEmail || role == kPassword || role == kShareInvite||role==kLocale||role==kRelease||role==kPrefabLabel) ? ui::UiTextControlKind::kEdit
                                   : ui::UiTextControlKind::kLabel;
    text->accessible_label = role == kDocument ? "Shared document"
                             : role == kInvite ? "Host ID"
                             : role == kEmail ? "Account email"
                             : role == kPassword ? "Account password"
                             : role == kShareInvite ? "Account invitation"
                             : role == kLocale ? "Language code"
                             : role == kRelease ? "Release number"
                             : role == kUid ? "My Aether ID" : role==kPrefabLabel?"Personal control label":role==kPrefabBadge?"Native prefab schema badge":"Editor status";
    root->texts.push_back(text);
    auto presenter = (role == kDocument ? factories->document : (role == kPassword||role==kInvite) ? factories->credentials : factories->text)(domain);
    presenter->control = text;
    presenter->window_presenter = window;
    presenter->control_id = role;
    root->presenters.push_back(presenter);
  }
  for(auto role:{kLocale,kRelease}){
    auto choice=EditorChoice::ptr::Create(ae::CreateWith{domain});choice->owner=root;choice->role=role;choice->selection_index=-1;choice->shown=false;choice->label=string(role==kLocale?"Language":"Release");root->choices.push_back(choice);
    auto presenter=factories->choice(domain);presenter->container=choice;presenter->window_presenter=window;presenter->control_id=role;presenter->notify_list_selection_change=true;
    presenter->layout_x=presenter->layout_y=presenter->layout_width=presenter->layout_height=0;root->presenters.push_back(presenter);
  }
  for (auto action : {kJoin, kUndo, kRedo, kLogin, kRegister, kLogout, kInviteUser,kShareInvite,kDownloadLocale,kUseLocale,kRefreshUpdates,kDownloadRelease,kApplyRelease,kPause,kResume,kRestartApply,kCrashModel,kCrashUi,kReplayFault,kCrashDecode,kGoogleLogin}) {
    auto button = EditorButton::ptr::Create(ae::CreateWith{domain});
    button->owner = root;
    button->action = action;
    button->label = string(action == kJoin ? "Join" : action == kUndo ? "Undo" : action == kRedo ? "Redo"
                          : action == kLogin ? "Sign in" : action == kRegister ? "Register" : action == kLogout ? "Sign out" : action==kInviteUser?"Create invite"
                          : action==kShareInvite?"Copy invite":action==kDownloadLocale?"Download language":action==kUseLocale?"Language":action==kRefreshUpdates?"Check for updates":action==kDownloadRelease?"Download release"
                          : action==kApplyRelease?"Apply data":action==kPause?"Pause":action==kResume?"Resume":action==kCrashModel?"Crash model":action==kCrashUi?"Crash UI logic":action==kReplayFault?"Replay last fault":action==kCrashDecode?"Corrupt UI ingress":action==kGoogleLogin?"Sign in with Google":"Restart and apply");
    button->BootstrapSetEnabled(false);
    root->buttons.push_back(button);
    auto presenter = factories->button(domain);
    presenter->button = button;
    presenter->window_presenter = window;
    presenter->control_id = action;
    presenter->layout_x=presenter->layout_y=presenter->layout_width=presenter->layout_height=0;
    root->presenters.push_back(presenter);
  }
  root->logo=factories->logo(domain);root->logo->window_presenter=window;root->logo->active=false;root->presenters.push_back(root->logo);
  root->Refresh();
  FinalizeDistilledGraph(*root);
  StabilizeDistilledPersistentSnapshot(*root);
  SaveDistilledRoot(*root);
  AuthorUiEventPrefabs(domain);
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
