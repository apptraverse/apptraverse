#include <windows.h>
#include <commctrl.h>
#ifdef RegisterClass
#  undef RegisterClass
#endif
#include "chat_windows_presenter.h"

#include <algorithm>
#include <cstdlib>
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_ui_environment.h"
#include "apptraverse/platform/windows/win_ui_utf8.h"
#include "chat_controls.h"
#include "chat_ui_model.h"

namespace apptraverse::chat {

WinChatTranscript::~WinChatTranscript() {
  if (control_) RemoveWindowSubclass(control_, OnMessage, 1);
}

void WinChatTranscript::Apply(gui::ChatUi const& model, ModelObjectProxy& proxy) {
  auto parent = static_cast<HWND>(model.presenter->NativeChildParentHandle());
  auto control = GetDlgItem(parent, kMessagesControl);
  if (!control) FatalWin32("Find chat transcript control", ERROR_INVALID_WINDOW_HANDLE);
  model_ = &model;
  proxy_ = &proxy;
  if (control_ != control) {
    if (control_) RemoveWindowSubclass(control_, OnMessage, 1);
    if (!SetWindowSubclass(control, OnMessage, 1, reinterpret_cast<DWORD_PTR>(this)))
      FatalWin32("Subclass chat transcript", GetLastError());
    control_ = control;
    restore_ = true;
  }
  if (!restore_ && message_ids_ == model.message_ids) return;
  restore_ = true;
  message_ids_ = model.message_ids;
  auto const& rows = model.connection.messages;
  message_starts_.clear();
  message_starts_.reserve(rows.size());
  int next = 0;
  for (auto const& row : rows) {
    message_starts_.push_back(next);
    next += static_cast<int>(ui::windows::Utf8ToWide(row).size()) + 2;
  }
  if (auto position = model.ResolveTranscriptScroll()) {
    auto const& row = rows[position->row];
    int const within = static_cast<int>(
        ui::windows::Utf8ToWide(row.substr(0, position->text_byte_offset)).size());
    auto line = SendMessageW(control_, EM_LINEFROMCHAR,
                             message_starts_[position->row] + within, 0);
    auto first = SendMessageW(control_, EM_GETFIRSTVISIBLELINE, 0, 0);
    SendMessageW(control_, EM_LINESCROLL, 0, line - first);
  } else if (model.TranscriptScroll().message_id.empty()) {
    SendMessageW(control_, WM_VSCROLL, SB_BOTTOM, 0);
  }
  restore_ = false;
}

void WinChatTranscript::Capture() {
  if (message_starts_.empty() || message_ids_.size() != message_starts_.size())
    return;
  SCROLLINFO info{sizeof(info), SIF_PAGE | SIF_POS | SIF_RANGE};
  if (!GetScrollInfo(control_, SB_VERT, &info))
    return;
  gui::TranscriptAnchor anchor;
  if (info.nPos < info.nMax - static_cast<int>(info.nPage) + 1) {
    auto first = SendMessageW(control_, EM_GETFIRSTVISIBLELINE, 0, 0);
    auto index = SendMessageW(control_, EM_LINEINDEX, first, 0);
    if (index < 0) return;
    auto row_end = std::upper_bound(message_starts_.begin(), message_starts_.end(), index);
    if (row_end == message_starts_.begin()) return;
    auto row = static_cast<std::size_t>(row_end - message_starts_.begin() - 1);
    if (message_ids_[row].empty()) return;
    auto const& text = model_->connection.messages.at(row);
    auto wide = ui::windows::Utf8ToWide(text);
    wide.resize(std::min(wide.size(), static_cast<std::size_t>(index - message_starts_[row])));
    anchor.message_id = message_ids_[row];
    anchor.text_byte_offset = static_cast<std::uint32_t>(ui::windows::WideToUtf8(wide).size());
  }
  proxy_->Invoke(gui::RootId(), &gui::ChatUi::ObserveTranscriptScroll, std::move(anchor));
}

LRESULT CALLBACK WinChatTranscript::OnMessage(HWND hwnd, UINT msg, WPARAM wparam,
                                               LPARAM lparam, UINT_PTR,
                                               DWORD_PTR opaque) {
  auto& self = *reinterpret_cast<WinChatTranscript*>(opaque);
  if (msg == WM_NCDESTROY) {
    self.control_ = nullptr;
    RemoveWindowSubclass(hwnd, OnMessage, 1);
    return DefSubclassProc(hwnd, msg, wparam, lparam);
  }
  if (msg == WM_SETTEXT || msg == WM_SIZE || msg == WM_SETFONT)
    self.restore_ = true;
  bool const can_scroll = msg == WM_MOUSEWHEEL || msg == WM_VSCROLL ||
                          msg == WM_KEYDOWN || msg == WM_LBUTTONUP;
  auto first = can_scroll ? SendMessageW(hwnd, EM_GETFIRSTVISIBLELINE, 0, 0) : 0;
  auto result = DefSubclassProc(hwnd, msg, wparam, lparam);
  if (can_scroll && !self.restore_ &&
      first != SendMessageW(hwnd, EM_GETFIRSTVISIBLELINE, 0, 0))
    self.Capture();
  return result;
}

void ConfigureChatWindowsPresentation(ui::UiLanguage language,
                       std::optional<ui::UiAppearancePreferences> appearance) {
  ui::windows::EnsureWinControlPresenterRegistration();
  EnsureChatWindowsPresenterRegistration();
  ui::windows::EnsureWinProcessDpiAwareness();
  ui::windows::WinUiEnvironment environment{nullptr};
  auto baseline = environment.snapshot();
  gui::UiFactories factories;
  factories.create_window = [](ae::Domain& d) {
    auto window = ChatDesktopWindowPresenter::ptr::Create(ae::CreateWith{d});
    window->show_state = ChatWindowState::ptr::Create(
        ae::CreateWith{d}.with_id(ae::ObjId{9499}));
    window->show_state->maximized = false;
    auto maximized_event = SetChatWindowMaximized::ptr::Create(
        ae::CreateWith{d}.with_id(ae::ObjId{9491}));
    maximized_event->value = false;
    maximized_event->SetObjectScope({{}, {}, true});
    maximized_event.SetFlags(maximized_event.flags() |
                              ae::ObjFlags::kUnloadedByDefault);
    window->maximized_event_prefab = std::move(maximized_event);
    return window;
  };
  factories.create_button = [](ae::Domain& d) {
    return ui::windows::WinPushButtonPresenter::ptr::Create(ae::CreateWith{d});
  };
  factories.create_text = [](ae::Domain& d) {
    return ui::windows::WinTextControlPresenter::ptr::Create(ae::CreateWith{d});
  };
  factories.create_list = [](ae::Domain& d) {
    return ChatParticipantsPresenter::ptr::Create(ae::CreateWith{d});
  };
  factories.startup_language = language;
  factories.prepare_device = [baseline, appearance](ui::UiDeviceState& device) {
    if (appearance) device.SetAppearance(*appearance);
    device.ObserveEnvironment(baseline, ui::UiEnvironmentReason::kStartup);
  };
  gui::ConfigureUiFactories(std::move(factories));
}

void ChatWindowState::SetMaximized(ae::ObjId prefab_id, bool next) {
  if (maximized == next) return;
  auto source = SetChatWindowMaximized::ptr::Declare(
      ae::CreateWith{*domain}.with_id(prefab_id));
  auto prefab = source.Load();
  if (!prefab) {
    WriteFatalStderr("cannot load the authored chat maximization event prefab\n");
    std::abort();
  }
  auto result = CloneCanonicalRoot(*domain, *prefab, *domain,
      {.stable_origin = source.id(), .stable_prefab_ids = {source.id()}});
  if (!result) {
    WriteFatalStderr("cannot clone the chat maximization event prefab\n");
    std::abort();
  }
  SetChatWindowMaximized::ptr event{result.root};
  event->value = next;
  CommitLocal(event);
}

void ChatWindowState::Apply(SetChatWindowMaximized const& event) {
  maximized = event.value;
  NoteMaterializedChange();
}

void ChatDesktopWindowPresenter::ObserveMaximized(bool maximized) {
  model_proxy->Invoke(show_state.id(), &ChatWindowState::SetMaximized,
                      maximized_event_prefab.id(), maximized);
}

void ChatParticipantsPresenter::OnLoad() {
  WinListContainerPresenter::OnLoad();
  auto const& chat = static_cast<gui::ChatUi const&>(*window_presenter->window);
  accessible_name_.Set(hwnd(), chat.Text(gui::Label::People));
}

void ChatParticipantsPresenter::OnUnload() {
  accessible_name_.Clear(hwnd());
  WinListContainerPresenter::OnUnload();
}

APPTRAVERSE_REGISTER(ChatParticipantsPresenter);
APPTRAVERSE_REGISTER(ChatWindowState);
APPTRAVERSE_REGISTER(SetChatWindowMaximized);
APPTRAVERSE_REGISTER(ChatDesktopWindowPresenter);
void EnsureChatWindowsPresenterRegistration() {
  (void)&g_apptraverse_registrar_ChatParticipantsPresenter;
  (void)&g_apptraverse_registrar_ChatWindowState;
  (void)&g_apptraverse_registrar_SetChatWindowMaximized;
  (void)&g_apptraverse_registrar_ChatDesktopWindowPresenter;
}

}  // namespace apptraverse::chat
