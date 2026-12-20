#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "apptraverse/chat_session.h"
#include "apptraverse/client_local_state.h"
#include "apptraverse/event_for.h"
#include "apptraverse/node_for.h"
#include "apptraverse/presenter.h"
#include "apptraverse/ui/ui_localization_string.h"
#include "apptraverse/ui/ui_presenters.h"
#include "apptraverse/ui/ui_text_control.h"
#include "chat_window_mode.h"

namespace apptraverse::chat::gui {
enum class Control : unsigned {
  UidLabel,
  Uid,
  Copy,
  Invite,
  Join,
  PeopleLabel,
  People,
  MessagesLabel,
  Messages,
  Input,
  Send,
  Status,
  Count
};
enum class Label : unsigned {
  Title,
  MyId,
  HostId,
  Copy,
  Join,
  People,
  Messages,
  Send,
  Message,
  Done,
  Connecting,
  Online,
  Offline,
  Unknown,
  TooLong,
  Rejected,
  Copied,
  CopyFailed,
  Quit,
  Edit,
  Cut,
  Paste,
  SelectAll,
  Count
};
struct Rect {
  int x{}, y{}, width{}, height{};
  AE_REFLECT_MEMBERS(x, y, width, height)
};
struct ControlState {
  std::string text;
  std::vector<std::string> rows;
  Rect frame;
  bool enabled, visible, read_only;
  AE_REFLECT_MEMBERS(text, rows, enabled, visible, read_only)
};
struct ConnectionState {
  std::string uid, invite, status;
  std::vector<std::string> people, messages;
  bool ready, in_room, online;
  bool operator==(ConnectionState const&) const = default;
  AE_REFLECT_MEMBERS(uid, invite, status, people, messages, ready, in_room,
                     online)
};
// Only these transport fields feed the chat controls. Delivery diagnostics
// remain available through ChatSession::View without scheduling UI model work.
struct ChatTransportUpdate {
  explicit ChatTransportUpdate(ChatView view);
  ConnectionState state{};
  std::vector<std::string> message_ids;
  ChatStatus status;
  bool operator==(ChatTransportUpdate const&) const = default;
};
// The offset is relative to the displayed UTF-8 message row. An empty ID means
// follow the newest message. An unresolved ID is retained in LOCAL for replay.
struct TranscriptAnchor {
  std::string message_id;
  std::uint32_t text_byte_offset{};
  AE_REFLECT_MEMBERS(message_id, text_byte_offset)
  bool operator==(TranscriptAnchor const&) const = default;
};
struct TranscriptPosition {
  std::size_t row;
  std::uint32_t text_byte_offset;
};
class ChatTranscriptScrollEvent;
class ChatTranscriptState : public NodeFor<ChatTranscriptState, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatTranscriptState",
                           ChatTranscriptState, ClientLocalState, 0)
 protected:
  ChatTranscriptState() = default;

 public:
  explicit ChatTranscriptState(ae::ObjProp p) : NodeFor{p} {}
  TranscriptAnchor anchor;
  AE_OBJECT_REFLECT(AE_MMBR(anchor))
  template <class D>
  void Load(ae::Version<0>, D& d) { d(base_, anchor); }
  template <class D>
  void Save(ae::Version<0>, D& d) const { d(base_, anchor); }
  void BindScrollPrefab(ae::ObjPtr<ChatTranscriptScrollEvent> prefab);
  void Observe(TranscriptAnchor value);
  void Apply(ChatTranscriptScrollEvent const& event);

 private:
  ae::ObjPtr<ChatTranscriptScrollEvent> prefab_;
};
class ChatTranscriptScrollEvent
    : public EventFor<ChatTranscriptState, ChatTranscriptScrollEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatTranscriptScrollEvent",
                           ChatTranscriptScrollEvent, Event, 0)
 protected:
  ChatTranscriptScrollEvent() = default;

 public:
  explicit ChatTranscriptScrollEvent(ae::ObjProp p) : EventFor{p} {}
  TranscriptAnchor anchor;
  AE_OBJECT_REFLECT(AE_MMBR(anchor))
};
struct EditingState {
  std::string name, draft, invite;
  bool host, sending, configured;
  std::uint64_t revision;
  int error_label;
  AE_REFLECT_MEMBERS(name, draft, invite, host, sending, configured, revision,
                     error_label)
};
struct Layout {
  int minimum_width, minimum_height;
  int margin, gap, label_width, button_width, body_top, input_height;
  AE_REFLECT_MEMBERS(minimum_width, minimum_height, margin, gap, label_width,
                     button_width, body_top, input_height)
};
class ChatUi;
struct UiFactories {
  std::function<ui::UiDesktopWindowPresenter::ptr(ae::Domain&)> create_window;
  std::function<ui::UiPushButtonPresenter::ptr(ae::Domain&)> create_button;
  std::function<ui::UiTextControlPresenter::ptr(ae::Domain&)> create_text;
  std::function<ui::UiListContainerPresenter::ptr(ae::Domain&)> create_list;
  std::function<void(ui::UiDeviceState&)> prepare_device;
  std::optional<ui::UiLanguage> startup_language;
};
UiFactories HeadlessUiFactories();
bool TryConfigureUiFactories(UiFactories factories);
void ConfigureUiFactories(UiFactories factories);
UiFactories const& PresentationFactories();
class ChatActionButton : public NodeFor<ChatActionButton, ui::UiPushButton> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatActionButton",
                           ChatActionButton, ui::UiPushButton, 0)
 protected:
  ChatActionButton() = default;

 public:
  explicit ChatActionButton(ae::ObjProp p) : NodeFor{p} {}
  ae::ObjPtr<ChatUi> owner;
  unsigned action{};
  bool shown{true};
  bool visible() const override { return shown; }
  std::uint32_t FocusControlAfterClick() const override;
  AE_OBJECT_REFLECT(AE_MMBR(owner), AE_MMBR(action), AE_MMBR(shown))
  template <class D>
  void Load(ae::Version<0>, D& d) {
    d(base_, owner, action, shown);
  }
  template <class D>
  void Save(ae::Version<0>, D& d) const {
    d(base_, owner, action, shown);
  }
  void CollectHistoricalCaptureLiveReferenceIds(
      std::set<ae::ObjId>& ids) const override {
    ids.insert(owner.id());
  }
  void HandlePushButtonClicked() override;
};
class ChatTextControl : public NodeFor<ChatTextControl, ui::UiTextControl> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatTextControl",
                           ChatTextControl, ui::UiTextControl, 0)
 protected:
  ChatTextControl() = default;

 public:
  explicit ChatTextControl(ae::ObjProp p) : NodeFor{p} {}
  ae::ObjPtr<ChatUi> owner;
  unsigned role{};
  AE_OBJECT_REFLECT(AE_MMBR(owner), AE_MMBR(role))
  template <class D>
  void Load(ae::Version<0>, D& d) {
    d(base_, owner, role);
  }
  template <class D>
  void Save(ae::Version<0>, D& d) const {
    d(base_, owner, role);
  }
  void CollectHistoricalCaptureLiveReferenceIds(
      std::set<ae::ObjId>& ids) const override {
    ids.insert(owner.id());
  }
  void HandleTextEdited() override;
  void HandleTextAccepted() override;
};
class ChatWindowPresenter : public ui::UiDesktopWindowPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatWindowPresenter",
                           ChatWindowPresenter, ui::UiDesktopWindowPresenter, 0)
 protected:
  ChatWindowPresenter() = default;

 public:
  explicit ChatWindowPresenter(ae::ObjProp p) : UiDesktopWindowPresenter{p} {}
  AE_OBJECT_REFLECT()
  template <class D>
  void Load(ae::Version<0>, D& d) {
    d(base_);
  }
  template <class D>
  void Save(ae::Version<0>, D& d) const {
    d(base_);
  }
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;
};
class ChatControlPresenter : public Presenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatControlPresenter",
                           ChatControlPresenter, Presenter, 0)
 protected:
  ChatControlPresenter() = default;

 public:
  explicit ChatControlPresenter(ae::ObjProp p) : Presenter{p} {}
  ae::ObjPtr<ChatUi> model;
  unsigned control;
  AE_OBJECT_REFLECT(AE_MMBR(model), AE_MMBR(control))
  template <class D>
  void Load(ae::Version<0>, D& d) {
    d(base_, model, control);
  }
  template <class D>
  void Save(ae::Version<0>, D& d) const {
    d(base_, model, control);
  }
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;
  bool ReadyForPresentation() const override;
};
class ChatUiEvent;
enum class Action : unsigned;
struct ChatNativePresentation {
  std::vector<ChatTextControl::ptr> text;
  std::vector<ChatActionButton::ptr> actions;
  std::vector<Presenter::ptr> presenters;
  AE_REFLECT_MEMBERS(text, actions, presenters)
};
class ChatLanguageEvent;
class ChatPreferences : public NodeFor<ChatPreferences> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatPreferences",
                           ChatPreferences, Node, 0)
 protected:
  ChatPreferences() = default;

 public:
  explicit ChatPreferences(ae::ObjProp prop) : NodeFor{prop} {
    SetObjectScope({obj_id, {}, false});
  }
  std::optional<ui::UiLanguage> language;
  ae::ObjPtr<ChatLanguageEvent> language_event;
  AE_OBJECT_REFLECT(AE_MMBR(language), AE_MMBR(language_event))
  template <class D>
  void Load(ae::Version<0>, D& d) { d(base_, language, language_event); }
  template <class D>
  void Save(ae::Version<0>, D& d) const { d(base_, language, language_event); }
  void SetLanguage(std::optional<ui::UiLanguage> choice);
  void Apply(ChatLanguageEvent const& event);
};
class ChatLanguageEvent : public EventFor<ChatPreferences, ChatLanguageEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatLanguageEvent",
                           ChatLanguageEvent, Event, 0)
 protected:
  ChatLanguageEvent() = default;

 public:
  explicit ChatLanguageEvent(ae::ObjProp prop) : EventFor{prop} {}
  std::optional<ui::UiLanguage> language;
  AE_OBJECT_REFLECT(AE_MMBR(language))
};
// Authored BACKING references belong to the transient UI graph. LOCAL roots
// receive the capabilities at session prepare without extending their schema.
struct ChatEventPrefabs {
  ae::ObjPtr<ChatUiEvent> ui;
  ae::ObjPtr<apptraverse::ui::SetUiLocalizationSlotUtf8Event> title;
  ae::ObjPtr<apptraverse::ui::ReplaceUiListRowsEvent> participants;
  ae::ObjPtr<ChatTranscriptScrollEvent> transcript;
  ae::ObjPtr<ChatWindowModeEvent> window_mode;
  AE_REFLECT_MEMBERS(ui, title, participants, transcript, window_mode)
};
struct ChatProfileRoots {
  ChatPreferences::ptr preferences;
  ChatTranscriptState::ptr transcript;
  ChatWindowModeState::ptr window_mode;
  ChatEventPrefabs events;
  AE_REFLECT_MEMBERS(preferences, transcript, window_mode, events)
};
class ChatUi : public NodeFor<ChatUi, ui::UiDesktopWindow> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatUi", ChatUi,
                           ui::UiDesktopWindow, 0)
 protected:
  ChatUi() = default;
  void OnClientSizeChanged() override;

 public:
  explicit ChatUi(ae::ObjProp p) : NodeFor{p} {}
  std::vector<ui::UiLocalizationString::ptr> labels;
  std::vector<ChatControlPresenter::ptr> presenters;
  std::vector<ControlState> controls;
  ConnectionState connection;
  EditingState editing;
  // Legacy Apple adapter descriptions remain source compatible. Native
  // non-Apple presentations use the standard control graph below.
  Layout layout;
  ChatNativePresentation native;
  ui::UiListContainer::ptr participants;
  std::uint64_t copy_request{};
  std::vector<std::string> message_ids;
  ChatProfileRoots profile_state;
  AE_OBJECT_REFLECT(AE_MMBR(labels), AE_MMBR(presenters), AE_MMBR(controls),
                    AE_MMBR(connection), AE_MMBR(editing),
                    AE_MMBR(native), AE_MMBR(participants),
                    AE_MMBR(copy_request), AE_MMBR(message_ids), AE_MMBR(profile_state))
  template <class D>
  void Load(ae::Version<0>, D& d) {
    d(base_, labels, presenters, controls, connection, editing, native,
      participants, copy_request, message_ids, profile_state);
    RequireLocalizedLabels();
  }
  template <class D>
  void Save(ae::Version<0>, D& d) const {
    d(base_, labels, presenters, controls, connection, editing, native,
      participants, copy_request, message_ids, profile_state);
  }
  std::string Text(Label label) const;
  void RequireLocalizedLabels() const;
  std::string Title() const;
  ControlState const& Get(Control control) const;
  void EditDraft(std::string text);
  void EditInvite(std::string text);
  void Send();
  void Join();
  void Copy();
  void PrepareLanguage(ui::UiLanguage language);
  void Resize(int width, int height);
  void ClipboardResult(bool success);
  void Configure(bool host, std::string name, std::string initial_host);
  void AcceptTransport(ChatTransportUpdate update);
  void AcceptTransport(ChatView view) {
    AcceptTransport(ChatTransportUpdate{std::move(view)});
  }
  void CompleteSend(std::uint64_t revision, bool committed);
  void BindCompanionSupply();
  bool WindowMaximized() const;
  void ObserveWindowMaximized(bool maximized);
  TranscriptAnchor TranscriptScroll() const;
  std::optional<TranscriptPosition> ResolveTranscriptScroll() const;
  void ObserveTranscriptScroll(TranscriptAnchor value);
  void Apply(ChatUiEvent const& event);
  void RefreshControls();
  // Runtime capabilities, bound only on the authoritative model thread.
  std::uint64_t next_send_id{};
  std::map<std::uint64_t, std::string> pending_sends;
  std::function<void(std::string, std::uint64_t)> send;
  std::function<void(std::string)> join;
  std::function<void()> create;

 private:
  bool initial_action_submitted_{false};
  bool compact_after_send_{false};
  ae::ObjPtr<ChatUiEvent> MakeEvent(Action action);
};
enum class Action : unsigned {
  Draft,
  Invite,
  SendStarted,
  SendCompleted,
  Transport,
  Configure,
  Feedback,
  Copy
};
class ChatUiEvent : public EventFor<ChatUi, ChatUiEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::gui::ChatUiEvent", ChatUiEvent,
                           Event, 0)
 protected:
  ChatUiEvent() = default;

 public:
  explicit ChatUiEvent(ae::ObjProp p) : EventFor{p} {}
  Action action;
  std::string text, second;
  bool flag;
  std::uint64_t revision;
  int first_value;
  ConnectionState connection;
  std::vector<std::string> message_ids;
  AE_OBJECT_REFLECT(AE_MMBR(action), AE_MMBR(text), AE_MMBR(second),
                    AE_MMBR(flag), AE_MMBR(revision), AE_MMBR(first_value),
                    AE_MMBR(connection), AE_MMBR(message_ids))
  template <class D>
  void Load(ae::Version<0>, D& d) {
    d(base_, action, text, second, flag, revision, first_value, connection,
      message_ids);
  }
  template <class D>
  void Save(ae::Version<0>, D& d) const {
    d(base_, action, text, second, flag, revision, first_value, connection,
      message_ids);
  }
};
struct Presentation {
  virtual ~Presentation() = default;
  virtual void Present(Control control, ControlState const& state,
                       ChatUi const& model) = 0;
  virtual void Remove(Control control) = 0;
  virtual void PresentWindow(ChatUi const& model) = 0;
  virtual void RemoveWindow() = 0;
};
inline ae::ObjId RootId() { return ae::ObjId{9500}; }
inline ae::ObjId PreferencesId() { return ae::ObjId{9470}; }
inline ae::ObjId LanguagePrefabId() { return ae::ObjId{9471}; }
inline ae::ObjId EventPrefabId() { return ae::ObjId{9490}; }
inline ae::ObjId TranscriptStateId() { return ae::ObjId{9475}; }
inline ae::ObjId TranscriptScrollPrefabId() { return ae::ObjId{9492}; }
inline ae::ObjId TitleEventPrefabId() { return ae::ObjId{9493}; }
inline ae::ObjId ParticipantsEventPrefabId() { return ae::ObjId{9494}; }
void EnsureUiRegistration();
void BuildUiBacking(ae::RamDomainStorage& backing);
ChatUi::ptr BuildUi(ae::Domain& domain);
ChatEventPrefabs AuthorChatUiCompanionSupply(ae::Domain& domain);
}  // namespace apptraverse::chat::gui
