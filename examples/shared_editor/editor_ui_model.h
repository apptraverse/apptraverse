#pragma once
#include "editor_session.h"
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
    kEmailLabel = 215, kPasswordLabel = 216;
class EditorUi;
class EditorUiEvent;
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
  AE_OBJECT_REFLECT(AE_MMBR(owner), AE_MMBR(role), AE_MMBR(document), AE_MMBR(credential_request), AE_MMBR(credential_mode))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, owner, role, document, credential_request, credential_mode); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, owner, role, document, credential_request, credential_mode); }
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
  std::vector<EditorText::ptr> texts;
  std::vector<EditorButton::ptr> buttons;
  std::vector<Presenter::ptr> presenters;
  AE_OBJECT_REFLECT(AE_MMBR(view), AE_MMBR(invite), AE_MMBR(account_input), AE_MMBR(credential_request), AE_MMBR(credential_mode), AE_MMBR(texts), AE_MMBR(buttons), AE_MMBR(presenters))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, view, invite, account_input, credential_request, credential_mode, texts, buttons, presenters); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, view, invite, account_input, credential_request, credential_mode, texts, buttons, presenters); }
  void Accept(EditorView value);
  void EditInvite(std::string value);
  void EditAccount(std::string value);
  void SubmitCredentials(unsigned mode, std::string password);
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
};
enum class UiAction : unsigned { View, Invite, Edit, Caret, Command, AccountInput, Authenticate };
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
  AE_OBJECT_REFLECT(AE_MMBR(action), AE_MMBR(view), AE_MMBR(text), AE_MMBR(revision), AE_MMBR(start), AE_MMBR(end), AE_MMBR(command))
};
struct UiFactories {
  std::function<ui::UiDesktopWindowPresenter::ptr(ae::Domain&)> window;
  std::function<ui::UiTextControlPresenter::ptr(ae::Domain&)> text, document;
  std::function<ui::UiPushButtonPresenter::ptr(ae::Domain&)> button;
  std::function<void(ui::UiDeviceState&)> prepare_device;
  std::function<ui::UiTextControlPresenter::ptr(ae::Domain&)> credentials;
};
void ConfigureFactories(UiFactories factories);
void EnsureUiRegistration();
void PrepareUiDevice(EditorUi& root);
void BuildUiBacking(ae::RamDomainStorage& backing);
int ExportUiSupply(std::filesystem::path const& path);
} // namespace apptraverse::example::shared_editor::gui
