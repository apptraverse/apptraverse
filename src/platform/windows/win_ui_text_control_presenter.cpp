// Define the Windows SDK accessibility GUIDs in this translation unit.
#define INITGUID
#include "apptraverse/platform/windows/win_ui_text_control_presenter.h"
#include <commctrl.h>
#include <objbase.h>
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "apptraverse/platform/windows/win_ui_utf8.h"
#include "apptraverse/platform/windows/win_ui_frame.h"
namespace apptraverse::ui::windows {
namespace {
std::wstring ReadText(HWND hwnd) {
  SetLastError(ERROR_SUCCESS);
  int length = GetWindowTextLengthW(hwnd);
  if (length == 0 && GetLastError() != ERROR_SUCCESS)
    FatalWin32("GetWindowTextLengthW text control", GetLastError());
  std::wstring value(length + 1, L'\0');
  int copied = GetWindowTextW(hwnd, value.data(), length + 1);
  if (copied == 0 && length != 0)
    FatalWin32("GetWindowTextW text control", GetLastError());
  value.resize(copied);
  return value;
}

std::wstring NativeEditText(std::string_view utf8) {
  auto const value = Utf8ToWide(utf8);
  std::wstring result;
  result.reserve(value.size());
  for (std::size_t i = 0; i < value.size(); ++i) {
    if (value[i] == L'\n' && (i == 0 || value[i - 1] != L'\r'))
      result.push_back(L'\r');
    result.push_back(value[i]);
  }
  return result;
}

void PaintPresentationLabel(HWND label, HDC dc, WinDesktopWindowPresenter const& desktop) {
  RECT bounds{};
  if (!GetClientRect(label, &bounds)) return;
  auto const font = reinterpret_cast<HFONT>(SendMessageW(label, WM_GETFONT, 0, 0));
  auto const previous = font ? SelectObject(dc, font) : nullptr;
  int const mode = SetBkMode(dc, TRANSPARENT);
  auto const foreground = desktop.PresentationForeground();
  auto const text = ReadText(label);
  if (!desktop.HasPresentationBackdrop() ||
      !TryDrawWinCompositedText(label, dc, bounds, text, kWinWrappedLabelDrawFlags, foreground)) {
    auto const brush = reinterpret_cast<HBRUSH>(SendMessageW(GetParent(label), WM_CTLCOLORSTATIC,
        reinterpret_cast<WPARAM>(dc), reinterpret_cast<LPARAM>(label)));
    FillRect(dc, &bounds, brush);
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &bounds, kWinWrappedLabelDrawFlags);
  }
  SetBkMode(dc, mode);
  if (previous) SelectObject(dc, previous);
}
}  // namespace
void WinAccessibleName::Set(HWND hwnd, std::string const& name) {
  if (name.empty())
    FatalWin32("Missing accessible control name", ERROR_INVALID_DATA);
  if (applied_ == name) return;
  if (!services_) {
    auto apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    com_initialized_ = SUCCEEDED(apartment);
    if (FAILED(apartment) && apartment != RPC_E_CHANGED_MODE)
      FatalWin32("CoInitializeEx accessibility", static_cast<DWORD>(apartment));
    auto result =
        CoCreateInstance(CLSID_AccPropServices, nullptr, CLSCTX_INPROC_SERVER,
                         IID_PPV_ARGS(&services_));
    if (FAILED(result))
      FatalWin32("Create accessibility services", static_cast<DWORD>(result));
  }
  auto result =
      services_->SetHwndPropStr(hwnd, OBJID_CLIENT, CHILDID_SELF,
                                PROPID_ACC_NAME, Utf8ToWide(name).c_str());
  if (FAILED(result))
    FatalWin32("Set accessible name", static_cast<DWORD>(result));
  applied_ = name;
}

void WinAccessibleName::Clear(HWND hwnd) {
  if (!services_) return;
  auto result = services_->ClearHwndProps(hwnd, OBJID_CLIENT, CHILDID_SELF,
                                          &PROPID_ACC_NAME, 1);
  if (FAILED(result))
    FatalWin32("Clear accessible name", static_cast<DWORD>(result));
  services_->Release();
  services_ = nullptr;
  if (com_initialized_) CoUninitialize();
  com_initialized_ = false;
  applied_.clear();
}

void WinTextControlPresenter::OnLoad() {
  auto parent = static_cast<HWND>(window_presenter->NativeChildParentHandle());
  auto kind = control->kind;
  wchar_t const* type = kind == UiTextControlKind::kLabel ? L"STATIC" : L"EDIT";
  DWORD style = WS_CHILD | (control->visible ? WS_VISIBLE : 0);
  if (kind == UiTextControlKind::kEdit)
    style |= WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP;
  if (kind == UiTextControlKind::kMultiline) {
    style |= WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL;
    if (!control->read_only) style |= WS_TABSTOP | ES_WANTRETURN;
  }
  hwnd_ =
      CreateWindowExW(0, type, L"", style, 0, 0, 0, 0, parent,
                      reinterpret_cast<HMENU>(static_cast<INT_PTR>(control_id)),
                      GetModuleHandleW(nullptr), nullptr);
  if (!hwnd_) FatalWin32("CreateWindowExW text control", GetLastError());
  SetLastError(ERROR_SUCCESS);
  auto previous =
      SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
  if (previous == 0 && GetLastError() != ERROR_SUCCESS)
    FatalWin32("SetWindowLongPtrW text control", GetLastError());
  if (!SetWindowSubclass(hwnd_, Subclass, 1, reinterpret_cast<DWORD_PTR>(this)))
    FatalWin32("SetWindowSubclass text control", GetLastError());
  if (kind == UiTextControlKind::kEdit)
    SendMessageW(hwnd_, EM_SETLIMITTEXT, 8192, 0);
  if (kind == UiTextControlKind::kMultiline)
    SendMessageW(hwnd_, EM_SETLIMITTEXT, 0, 0);
  WinDesktopWindowPresenter::FromNativeWindow(parent)->RegisterChildControl(
      hwnd_, control_id);
  OnModelChanged();
}
void WinTextControlPresenter::OnModelChanged() {
  applying_ = true;
  if (control->kind != UiTextControlKind::kLabel)
    accessible_name_.Set(hwnd_, control->accessible_label);
  SetNativeControlStateIfChanged(hwnd_, control->enabled, control->visible);
  if (control->revision >= pending_edit) {
    auto value = control->text;
    auto const multiline = control->kind == UiTextControlKind::kMultiline;
    if (multiline && !control->rows.empty()) {
      value.clear();
      for (std::size_t i = 0; i < control->rows.size(); ++i) {
        if (i != 0) value += "\r\n";
        value += control->rows[i];
      }
    }
    auto text = multiline ? NativeEditText(value) : Utf8ToWide(value);
    if (ReadText(hwnd_) != text) {
      if (!SetWindowTextW(hwnd_, text.c_str()))
        FatalWin32("SetWindowTextW text control", GetLastError());
      if (control->kind == UiTextControlKind::kMultiline) {
        SendMessageW(hwnd_, EM_SETSEL, text.size(), text.size());
        SendMessageW(hwnd_, EM_SCROLLCARET, 0, 0);
      }
    }
  }
  if ((control->kind == UiTextControlKind::kEdit ||
      control->kind == UiTextControlKind::kMultiline) &&
      ((GetWindowLongPtrW(hwnd_, GWL_STYLE) & ES_READONLY) != 0) != control->read_only)
    SendMessageW(hwnd_, EM_SETREADONLY, control->read_only, 0);
  applying_ = false;
  WinDesktopWindowPresenter::FromNativeWindow(GetParent(hwnd_))
      ->RefreshLayout();
}
bool WinTextControlPresenter::OnCommand(std::uint32_t,
                                        std::uint16_t notification) {
  if (notification != EN_CHANGE || applying_ || control->read_only)
    return false;
  QueueEditedFromUi(WideToUtf8(ReadText(hwnd_)));
  return true;
}
LRESULT CALLBACK WinTextControlPresenter::Subclass(HWND hwnd, UINT msg,
                                                   WPARAM w, LPARAM l, UINT_PTR,
                                                   DWORD_PTR data) {
  auto* self = reinterpret_cast<WinTextControlPresenter*>(data);
  if (self->control->kind == UiTextControlKind::kLabel) {
    auto const* desktop = WinDesktopWindowPresenter::FromNativeWindow(GetParent(hwnd));
    if (desktop && (desktop->FitsPresentationContent() || desktop->HasPresentationBackdrop())) {
      if (msg == WM_ERASEBKGND) return 1;
      if (msg == WM_PRINTCLIENT) {
        PaintPresentationLabel(hwnd, reinterpret_cast<HDC>(w), *desktop);
        return 0;
      }
      if (msg == WM_PAINT) {
        PAINTSTRUCT paint{};
        auto const dc = BeginPaint(hwnd, &paint);
        if (dc) PaintPresentationLabel(hwnd, dc, *desktop);
        EndPaint(hwnd, &paint);
        return 0;
      }
      if (msg == WM_SETTEXT || msg == WM_SETFONT) {
        auto const result = DefSubclassProc(hwnd, msg, w, msg == WM_SETFONT ? FALSE : l);
        if (msg == WM_SETTEXT || l) InvalidateRect(hwnd, nullptr, FALSE);
        return result;
      }
    }
  }
  if (msg == WM_GETDLGCODE && self->control->kind == UiTextControlKind::kEdit) {
    auto const* input = reinterpret_cast<MSG const*>(l);
    if (input && input->message == WM_KEYDOWN && input->wParam == VK_RETURN)
      return DLGC_WANTMESSAGE;
  }
  if (msg == WM_KEYDOWN && w == VK_RETURN &&
      self->control->kind == UiTextControlKind::kEdit) {
    self->QueueAcceptFromUi();
    return 0;
  }
  if (msg == WM_CHAR && w == VK_RETURN &&
      self->control->kind == UiTextControlKind::kEdit)
    return 0;
  return DefSubclassProc(hwnd, msg, w, l);
}
void WinTextControlPresenter::OnUnload() {
  WinDesktopWindowPresenter::FromNativeWindow(GetParent(hwnd_))
      ->UnregisterChildControl(hwnd_);
  accessible_name_.Clear(hwnd_);
  RemoveWindowSubclass(hwnd_, Subclass, 1);
  if (!DestroyWindow(hwnd_))
    FatalWin32("DestroyWindow text control", GetLastError());
  hwnd_ = nullptr;
}
}  // namespace apptraverse::ui::windows
