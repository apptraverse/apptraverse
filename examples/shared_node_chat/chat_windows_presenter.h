#pragma once

#include <string>
#include <vector>
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "apptraverse/platform/windows/win_ui_text_control_presenter.h"

namespace apptraverse::chat {

namespace gui {
class ChatUi;
}

class WinChatTranscript {
 public:
  ~WinChatTranscript();
  void Apply(gui::ChatUi const& model, ModelObjectProxy& proxy);

 private:
  static LRESULT CALLBACK OnMessage(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
  void Capture();
  HWND control_{};
  gui::ChatUi const* model_{};
  ModelObjectProxy* proxy_{};
  std::vector<std::string> message_ids_;
  std::vector<int> message_starts_;
  bool restore_{true};
};

class SetChatWindowMaximized;

class ChatWindowState : public NodeFor<ChatWindowState, ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::ChatWindowState",
                           ChatWindowState, ClientLocalState, 0)
 protected:
  ChatWindowState() = default;

 public:
  explicit ChatWindowState(ae::ObjProp prop) : NodeFor{prop} {}
  bool maximized{};
  AE_OBJECT_REFLECT(AE_MMBR(maximized))
  template <typename D>
  void Load(ae::Version<0>, D& d) {
    d(base_, maximized);
  }
  template <typename D>
  void Save(ae::Version<0>, D& d) const {
    d(base_, maximized);
  }
  void SetMaximized(ae::ObjId prefab_id, bool value);
  void Apply(SetChatWindowMaximized const& event);
};

class SetChatWindowMaximized
    : public EventFor<ChatWindowState, SetChatWindowMaximized> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::SetChatWindowMaximized",
                           SetChatWindowMaximized, Event, 0)
 protected:
  SetChatWindowMaximized() = default;

 public:
  explicit SetChatWindowMaximized(ae::ObjProp prop) : EventFor{prop} {}
  bool value{};
  AE_OBJECT_REFLECT(AE_MMBR(value))
};

class ChatDesktopWindowPresenter : public ui::windows::WinDesktopWindowPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::ChatDesktopWindowPresenter",
                           ChatDesktopWindowPresenter,
                           ui::windows::WinDesktopWindowPresenter, 0)
 protected:
  ChatDesktopWindowPresenter() = default;
 public:
  explicit ChatDesktopWindowPresenter(ae::ObjProp prop)
      : WinDesktopWindowPresenter{prop} {}
  ChatWindowState::ptr show_state;
  SetChatWindowMaximized::ptr maximized_event_prefab;
  AE_OBJECT_REFLECT(AE_MMBR(show_state), AE_MMBR(maximized_event_prefab))
  template <typename D>
  void Load(ae::Version<0>, D& d) {
    d(base_, show_state, maximized_event_prefab);
  }
  template <typename D>
  void Save(ae::Version<0>, D& d) const {
    d(base_, show_state, maximized_event_prefab);
  }

  std::optional<bool> SavedMaximization() const override {
    return show_state->maximized;
  }
  void ObserveMaximized(bool maximized) override;
};

class ChatParticipantsPresenter
    : public ui::windows::WinListContainerPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::chat::ChatParticipantsPresenter",
                           ChatParticipantsPresenter,
                           ui::windows::WinListContainerPresenter, 0)
 protected:
  ChatParticipantsPresenter() = default;

 public:
  explicit ChatParticipantsPresenter(ae::ObjProp prop)
      : WinListContainerPresenter{prop} {}
  template <typename D> void Load(ae::Version<0>, D& d) { d(base_); }
  template <typename D> void Save(ae::Version<0>, D& d) const { d(base_); }
  void OnLoad() override;
  void OnUnload() override;

 private:
  ui::windows::WinAccessibleName accessible_name_;
};

void EnsureChatWindowsPresenterRegistration();
void ConfigureChatWindowsPresentation(
    ui::UiLanguage language,
    std::optional<ui::UiAppearancePreferences> appearance = {});

}  // namespace apptraverse::chat
