#pragma once
#include "editor_session.h"
#include "editor_update.h"
#include "apptraverse/event_for.h"
#include "apptraverse/node_for.h"
#include "apptraverse/ui/ui_presenters.h"
#include "apptraverse/ui/ui_text_control.h"

namespace apptraverse::example::shared_editor::gui {
inline ae::ObjId RootId() { return ae::ObjId{19500}; }
inline constexpr unsigned kUid = 201, kInvite = 202, kJoin = 203,
    kUndo = 204, kRedo = 205, kDocument = 206, kStatus = 207,
    kEmail = 208, kPassword = 209, kLogin = 210, kRegister = 211,
    kLogout = 212, kInviteUser = 213, kShareInvite = 214,
    kEmailLabel = 215, kPasswordLabel = 216,kLogo=217,kLocale=218,
    kDownloadLocale=219,kUseLocale=220,kRefreshUpdates=221,kRelease=222,
    kDownloadRelease=223,kApplyRelease=224,kPause=225,kResume=226,
    kRestartApply=227,kUpdateStatus=228,kCrashModel=229,kCrashUi=230,kReplayFault=231;
class EditorUi;
class EditorUiEvent;
class EditorChoiceEvent;
class EditorChoice:public NodeFor<EditorChoice,ui::UiListContainer>{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::EditorChoice",EditorChoice,ui::UiListContainer,0)
 protected:EditorChoice()=default;
 public:
  explicit EditorChoice(ae::ObjProp p):NodeFor{p}{}
  ae::ObjPtr<EditorUi> owner;unsigned role{};bool shown{};
  ui::UiLocalizationString::ptr label;
  std::vector<std::string> values;
  AE_OBJECT_REFLECT(AE_MMBR(owner),AE_MMBR(role),AE_MMBR(shown),AE_MMBR(values),AE_MMBR(label))
  template<class D>void Load(ae::Version<0>,D& d){d(base_,owner,role,shown,values,label);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_,owner,role,shown,values,label);}
  void SetOptions(std::vector<std::string> options,std::vector<std::string> labels,std::string selected);
  void Apply(EditorChoiceEvent const& event);
  void HandleListRowSelectionChanged(std::size_t index)override;
  void CollectHistoricalCaptureLiveReferenceIds(std::set<ae::ObjId>& ids)const override{ids.insert(owner.id());}
};
class EditorChoiceEvent:public EventFor<EditorChoice,EditorChoiceEvent>{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::EditorChoiceEvent",EditorChoiceEvent,Event,0)
 protected:EditorChoiceEvent()=default;
 public:
  explicit EditorChoiceEvent(ae::ObjProp p):EventFor{p}{}
  std::vector<std::string> values;std::vector<ui::UiListRow::ptr> rows;int selected{-1};
  AE_OBJECT_REFLECT(AE_MMBR(values),AE_MMBR(rows),AE_MMBR(selected))
};
class EditorLogoPresenter : public Presenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::EditorLogoPresenter",EditorLogoPresenter,Presenter,0)
 protected:EditorLogoPresenter()=default;
 public:
  std::filesystem::path bitmap_profile; // Runtime prepared LOCAL cache context.
  explicit EditorLogoPresenter(ae::ObjProp p):Presenter{p}{}
  ReleaseImageControl::ptr control;
  ui::UiWindowPresenter::ptr window_presenter;
  bool active{};
  unsigned control_id{kLogo};
  AE_OBJECT_REFLECT(AE_MMBR(control),AE_MMBR(window_presenter),AE_MMBR(active),AE_MMBR(control_id))
  template<class D>void Load(ae::Version<0>,D& d){d(base_,control,window_presenter,active,control_id);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_,control,window_presenter,active,control_id);}
  bool ReadyForPresentation()const override{return window_presenter->presentation_loaded;}
  bool EnabledForPresentation()const override{return active;}
};
class EditorText : public NodeFor<EditorText, ui::UiTextControl> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::EditorText", EditorText, ui::UiTextControl, 0)
 protected:
  EditorText() = default;
 public:
  explicit EditorText(ae::ObjProp p) : NodeFor{p} {}
  ae::ObjPtr<EditorUi> owner;
  unsigned role{};
  EditorView document;
  std::uint64_t credential_request{};
  unsigned credential_mode{};
  // Graph reflection exposes links; native Load/Save below owns the complete
  // scalar schema without one excessively nested MSVC reflection initializer.
  AE_OBJECT_REFLECT(AE_MMBR(owner))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_,owner,role);d(document);d(credential_request,credential_mode); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_,owner,role);d(document);d(credential_request,credential_mode); }
  void CollectHistoricalCaptureLiveReferenceIds(std::set<ae::ObjId>& ids) const override { ids.insert(owner.id()); }
  void HandleTextEdited() override;
  void HandleTextAccepted() override;
};
class EditorButton : public NodeFor<EditorButton, ui::UiPushButton> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::EditorButton", EditorButton, ui::UiPushButton, 0)
 protected:
  EditorButton() = default;
 public:
  explicit EditorButton(ae::ObjProp p) : NodeFor{p} {}
  ae::ObjPtr<EditorUi> owner;
  unsigned action{};
  bool shown{true};
  bool visible()const override{return shown;}
  AE_OBJECT_REFLECT(AE_MMBR(owner), AE_MMBR(action),AE_MMBR(shown))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, owner, action,shown); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, owner, action,shown); }
  void CollectHistoricalCaptureLiveReferenceIds(std::set<ae::ObjId>& ids) const override { ids.insert(owner.id()); }
  void HandlePushButtonClicked() override;
};
class EditorUi : public NodeFor<EditorUi, ui::UiDesktopWindow> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::EditorUi", EditorUi, ui::UiDesktopWindow, 0)
 protected:
  EditorUi() = default;
 public:
  explicit EditorUi(ae::ObjProp p) : NodeFor{p} {}
  EditorView view;
  std::string invite;
  std::string account_input;
  std::uint64_t credential_request{};
  unsigned credential_mode{};
  EditorUpdateView update;
  ReleaseDefinition::ptr release_definition;
  ReleaseDeployment::ptr deployment;
  EditorLogoPresenter::ptr logo;
  std::string locale_input{"ru"},release_input{"1"};
  bool updates_enabled{};
  bool diagnostics_enabled{};
  bool invitation_ready{};
  std::uint64_t copy_request{};
  std::uint64_t join_request{};
  std::string feedback;
  std::vector<EditorText::ptr> texts;
  std::vector<EditorButton::ptr> buttons;
  std::vector<EditorChoice::ptr> choices;
  std::vector<Presenter::ptr> presenters;
  AE_OBJECT_REFLECT(AE_MMBR(release_definition),AE_MMBR(deployment),AE_MMBR(logo),AE_MMBR(texts),AE_MMBR(buttons),AE_MMBR(choices),AE_MMBR(presenters))
  template<class D> void Load(ae::Version<0>, D& d) {
    d(base_,view,invite,account_input,credential_request,credential_mode);
    d(update,release_definition,deployment,logo);d(locale_input,release_input,updates_enabled,invitation_ready,diagnostics_enabled);
    d(copy_request,join_request,feedback);d(texts,buttons,choices,presenters);
  }
  template<class D> void Save(ae::Version<0>, D& d) const {
    d(base_,view,invite,account_input,credential_request,credential_mode);
    d(update,release_definition,deployment,logo);d(locale_input,release_input,updates_enabled,invitation_ready,diagnostics_enabled);
    d(copy_request,join_request,feedback);d(texts,buttons,choices,presenters);
  }
  void Accept(EditorView value);
  void EditInvite(std::string value);
  void EditAccount(std::string value);
  void SubmitCredentials(unsigned mode, std::string password);
  void ClipboardResult(bool success);
  void SubmitPrivateJoin(std::string invitation);
  void EnableDiagnostics();
  void DiagnosticResult(std::string message);
  void EditUpdateInput(unsigned role,std::string value);
  void AcceptUpdate(EditorUpdateView value,ReleaseDefinition::ptr definition);
  void ReplaceText(std::uint64_t revision, std::string value, std::uint64_t sequence);
  void MoveCaret(std::uint64_t revision, std::uint64_t start, std::uint64_t end);
  void Action(unsigned action);
  void Apply(EditorUiEvent const& event);
  void Refresh();
  void SyncAccountLayout();
  // Worker-affine runtime capabilities. Never serialized or installed in UI mirrors.
  std::function<void(std::uint64_t, std::string, std::uint64_t)> edit;
  std::function<void(std::uint64_t, std::uint64_t, std::uint64_t)> caret;
  std::function<void(std::string)> join;
  std::function<void()> undo, redo;
  std::function<void(bool, std::string, std::string)> authenticate;
  std::function<void()> sign_out;
  std::function<void(std::string)> invite_user;
  std::function<void(unsigned,std::string)> update_action;
  std::function<void(unsigned)> diagnostic_action;
};
enum class UiAction : unsigned { View, Invite, Edit, Caret, Command, AccountInput, Authenticate,Update,UpdateInput,Clipboard,Diagnostic };
class EditorUiEvent : public EventFor<EditorUi, EditorUiEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::EditorUiEvent", EditorUiEvent, Event, 0)
 protected:
  EditorUiEvent() = default;
 public:
  explicit EditorUiEvent(ae::ObjProp p) : EventFor{p} {}
  UiAction action{};
  EditorView view;
  std::string text;
  std::uint64_t revision{}, start{}, end{};
  unsigned command{};
  EditorUpdateView update;
  ReleaseDefinition::ptr definition;
  AE_OBJECT_REFLECT(AE_MMBR(definition))
  template<class D>void Load(ae::Version<0>,D& d){d(base_,action,view);d(text,revision,start,end,command);d(update,definition);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_,action,view);d(text,revision,start,end,command);d(update,definition);}
};
struct UiFactories {
  std::function<ui::UiDesktopWindowPresenter::ptr(ae::Domain&)> window;
  std::function<ui::UiTextControlPresenter::ptr(ae::Domain&)> text, document;
  std::function<ui::UiPushButtonPresenter::ptr(ae::Domain&)> button;
  std::function<void(ui::UiDeviceState&)> prepare_device;
  std::function<ui::UiTextControlPresenter::ptr(ae::Domain&)> credentials;
  std::function<EditorLogoPresenter::ptr(ae::Domain&)> logo;
  std::function<ui::UiListContainerPresenter::ptr(ae::Domain&)> choice;
};
void ConfigureFactories(UiFactories factories);
void EnsureUiRegistration();
void PrepareUiDevice(EditorUi& root);
void BuildUiBacking(ae::RamDomainStorage& backing);
int ExportUiSupply(std::filesystem::path const& path);
} // namespace apptraverse::example::shared_editor::gui
