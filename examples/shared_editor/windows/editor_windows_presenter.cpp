#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "editor_windows_presenter.h"
#include <algorithm>
#include <commctrl.h>
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_ui_environment.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"
#include "apptraverse/platform/windows/win_ui_utf8.h"
namespace apptraverse::example::shared_editor::gui {
APPTRAVERSE_REGISTER(EditorWindowsPresenter);
class EditorWindowsCredentials : public ui::UiTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeCredentialsPresenter", EditorWindowsCredentials, ui::UiTextControlPresenter, 0)
 protected: EditorWindowsCredentials() = default;
 public:
  explicit EditorWindowsCredentials(ae::ObjProp p) : UiTextControlPresenter{p} {}
  template<class D> void Load(ae::Version<0>,D& d){d(base_);}
  template<class D> void Save(ae::Version<0>,D& d)const{d(base_);}
  void OnLoad() override;
  void OnModelChanged() override;
  void OnUnload() override;
  bool OnCommand(std::uint32_t,std::uint16_t) override { return true; }
 private:
  static LRESULT CALLBACK Key(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
  HWND hwnd_{};
  std::uint64_t request_{};
  ui::windows::WinAccessibleName accessible_;
};
APPTRAVERSE_REGISTER(EditorWindowsCredentials);
class EditorWindowsChoice:public ui::windows::WinListContainerPresenter{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeChoicePresenter",EditorWindowsChoice,ui::windows::WinListContainerPresenter,0)
 protected:EditorWindowsChoice()=default;
 public:
  explicit EditorWindowsChoice(ae::ObjProp p):WinListContainerPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  bool EnabledForPresentation()const override{return static_cast<EditorChoice const&>(*container).shown;}
  void OnLoad()override{WinListContainerPresenter::OnLoad();name_.Set(hwnd(),static_cast<EditorChoice const&>(*container).label->Resolve(0));}
  void OnModelChanged()override{WinListContainerPresenter::OnModelChanged();name_.Set(hwnd(),static_cast<EditorChoice const&>(*container).label->Resolve(0));}
  void OnUnload()override{name_.Clear(hwnd());WinListContainerPresenter::OnUnload();}
 private:ui::windows::WinAccessibleName name_;
};
APPTRAVERSE_REGISTER(EditorWindowsChoice);
namespace {
using ui::windows::Utf8ToWide;
using ui::windows::WideToUtf8;
using ui::windows::WinDesktopWindowPresenter;
std::wstring Read(HWND hwnd) {
  int count = GetWindowTextLengthW(hwnd);
  std::wstring text(count + 1, L'\0');
  text.resize(GetWindowTextW(hwnd, text.data(), count + 1));
  return text;
}
std::string Portable(std::wstring text) {
  std::wstring result;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == L'\r' && i + 1 < text.size() && text[i + 1] == L'\n') continue;
    result += text[i];
  }
  return WideToUtf8(result);
}
std::wstring Native(std::string const& text) {
  auto wide = Utf8ToWide(text);
  std::wstring result;
  for (auto c : wide) { if (c == L'\n') result += L'\r'; result += c; }
  return result;
}
std::uint64_t ScalarAt(std::wstring const& text, std::size_t index) {
  std::uint64_t result = 0;
  for (std::size_t i = 0; i < std::min(index, text.size()); ++i) {
    if (text[i] == L'\r' && i + 1 < text.size() && text[i + 1] == L'\n') continue;
    if (text[i] >= 0xdc00 && text[i] <= 0xdfff && i && text[i - 1] >= 0xd800 && text[i - 1] <= 0xdbff) continue;
    ++result;
  }
  return result;
}
std::size_t NativeAt(std::wstring const& text, std::uint64_t scalar) {
  std::size_t index = 0;
  for (std::uint64_t count = 0; count < scalar && index < text.size(); ++count) {
    if (text[index] == L'\r' && index + 1 < text.size() && text[index + 1] == L'\n') ++index;
    if (text[index] >= 0xd800 && text[index] <= 0xdbff && index + 1 < text.size() && text[index + 1] >= 0xdc00 && text[index + 1] <= 0xdfff) ++index;
    ++index;
  }
  return index;
}
}
void ConfigureWindowsUi() {
  ui::windows::EnsureWinControlPresenterRegistration();
  (void)&g_apptraverse_registrar_EditorWindowsPresenter;
  ui::windows::EnsureWinProcessDpiAwareness();
  ui::windows::WinUiEnvironment environment{nullptr};
  auto baseline = environment.snapshot();
  ConfigureFactories({
    [](ae::Domain& d) { return WinDesktopWindowPresenter::ptr::Create(ae::CreateWith{d}); },
    [](ae::Domain& d) { return ui::windows::WinTextControlPresenter::ptr::Create(ae::CreateWith{d}); },
    [](ae::Domain& d) { return EditorWindowsPresenter::ptr::Create(ae::CreateWith{d}); },
    [](ae::Domain& d) { return ui::windows::WinPushButtonPresenter::ptr::Create(ae::CreateWith{d}); },
    [baseline](ui::UiDeviceState& device) { device.ObserveEnvironment(baseline, ui::UiEnvironmentReason::kStartup); },
    [](ae::Domain& d) { return EditorWindowsCredentials::ptr::Create(ae::CreateWith{d}); },
    [](ae::Domain& d) { return CreateWindowsLogo(d); },
    [](ae::Domain& d) { return EditorWindowsChoice::ptr::Create(ae::CreateWith{d}); }});
}
void EditorWindowsCredentials::OnLoad() {
  auto parent=static_cast<HWND>(window_presenter->NativeChildParentHandle());
  hwnd_=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_BORDER|ES_PASSWORD|ES_AUTOHSCROLL,
      0,0,0,0,parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(control_id)),GetModuleHandleW(nullptr),nullptr);
  if(!hwnd_)FatalWin32("Create editor credential field",GetLastError());
  SetWindowLongPtrW(hwnd_,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
  if(!SetWindowSubclass(hwnd_,Key,21,reinterpret_cast<DWORD_PTR>(this)))apptraverse::FatalWin32("Subclass editor credential control",GetLastError());
  accessible_.Set(hwnd_,"Account password");
  WinDesktopWindowPresenter::FromNativeWindow(parent)->RegisterChildControl(hwnd_,control_id);
  request_=static_cast<EditorText const&>(*control).credential_request;
  OnModelChanged();
}
void EditorWindowsCredentials::OnModelChanged() {
  auto const& model=static_cast<EditorText const&>(*control);
  accessible_.Set(hwnd_,model.accessible_label);
  EnableWindow(hwnd_,model.role==kInvite?!model.read_only:!model.document.account_busy);
  ShowWindow(hwnd_,model.visible?SW_SHOWNA:SW_HIDE);
  if(model.credential_request!=request_){
    request_=model.credential_request;
    auto password=Portable(Read(hwnd_));
    if(model.role==kInvite)model_proxy->Invoke(model.owner.id(),&EditorUi::SubmitPrivateJoin,std::move(password));
    else model_proxy->Invoke(model.owner.id(),&EditorUi::SubmitCredentials,model.credential_mode,std::move(password));
  }
  if(model.role==kInvite?model.document.in_room:model.document.signed_in)SetWindowTextW(hwnd_,L"");
}
LRESULT CALLBACK EditorWindowsCredentials::Key(HWND hwnd,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR opaque){
  auto& self=*reinterpret_cast<EditorWindowsCredentials*>(opaque);
  if(message==WM_KEYDOWN&&w==VK_RETURN){
    auto const& model=static_cast<EditorText const&>(*self.control);
    self.model_proxy->Invoke(model.owner.id(),&EditorUi::Action,model.role==kInvite?kJoin:kLogin);return 0;
  }
  if(message==WM_CHAR&&w==VK_RETURN)return 0;
  return DefSubclassProc(hwnd,message,w,l);
}
void EditorWindowsCredentials::OnUnload(){
  WinDesktopWindowPresenter::FromNativeWindow(GetParent(hwnd_))->UnregisterChildControl(hwnd_);
  accessible_.Clear(hwnd_);RemoveWindowSubclass(hwnd_,Key,21);DestroyWindow(hwnd_);hwnd_=nullptr;
}
void EditorWindowsPresenter::OnLoad() {
  auto parent = static_cast<HWND>(window_presenter->NativeChildParentHandle());
  hwnd_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
      WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
      0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(control_id)),
      GetModuleHandleW(nullptr), nullptr);
  if (!hwnd_) FatalWin32("Create shared editor", GetLastError());
  SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
  if (!SetWindowSubclass(hwnd_, Subclass, 19, reinterpret_cast<DWORD_PTR>(this)))
    FatalWin32("Subclass shared editor", GetLastError());
  SendMessageW(hwnd_, EM_SETLIMITTEXT, 0, 0);
  accessible_.Set(hwnd_, "Shared document");
  WinDesktopWindowPresenter::FromNativeWindow(parent)->RegisterChildControl(hwnd_, control_id);
  OnModelChanged();
}
void EditorWindowsPresenter::OnModelChanged() {
  auto const& model = static_cast<EditorText const&>(*control);
  accessible_.Set(hwnd_,model.accessible_label);
  applying_ = true;
  EnableWindow(hwnd_, model.enabled);
  SendMessageW(hwnd_, EM_SETREADONLY, model.read_only, 0);
  auto current = Read(hwnd_);
  auto desired = Native(model.text);
  // Publications older than a pending native draft cannot overwrite that draft.
  if (model.document.edit_sequence >= edit_sequence_) {
    if (current != desired) {
      DWORD start{}, end{};
      SendMessageW(hwnd_, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
      auto start_scalar = ScalarAt(current, start), end_scalar = ScalarAt(current, end);
      SetWindowTextW(hwnd_, desired.c_str());
      SendMessageW(hwnd_, EM_SETSEL, NativeAt(desired, start_scalar), NativeAt(desired, end_scalar));
      SendMessageW(hwnd_, EM_EMPTYUNDOBUFFER, 0, 0);
    }
    shown_ = model.text;
    shown_revision_ = model.document.revision;
    edit_sequence_ = model.document.edit_sequence;
  }
  applying_ = false;
  InvalidateRect(hwnd_, nullptr, FALSE);
}
bool EditorWindowsPresenter::OnCommand(std::uint32_t, std::uint16_t notification) {
  if (notification != EN_CHANGE || applying_) return false;
  auto const& model = static_cast<EditorText const&>(*control);
  auto text = Portable(Read(hwnd_));
  model_proxy->Invoke(model.owner.id(), &EditorUi::ReplaceText, shown_revision_, text, ++edit_sequence_);
  SelectionChanged();
  return true;
}
void EditorWindowsPresenter::SelectionChanged() {
  if (applying_) return;
  DWORD start{}, end{};
  SendMessageW(hwnd_, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
  if (start == last_start_ && end == last_end_) return;
  last_start_ = start; last_end_ = end;
  auto const& model = static_cast<EditorText const&>(*control);
  auto text = Read(hwnd_);
  model_proxy->Invoke(model.owner.id(), &EditorUi::MoveCaret, shown_revision_, ScalarAt(text, start), ScalarAt(text, end));
}
void EditorWindowsPresenter::PaintCarets(HDC dc) {
  auto const& model = static_cast<EditorText const&>(*control);
  auto text = Read(hwnd_);
  // A pending draft has a different coordinate space until acknowledged.
  if (Portable(text) != model.text) return;
  auto old_font = SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(hwnd_, WM_GETFONT, 0, 0)));
  TEXTMETRICW metrics{}; GetTextMetricsW(dc, &metrics);
  RECT bounds{}; GetClientRect(hwnd_, &bounds);
  unsigned collision = 0;
  for (auto const& peer : model.document.carets) {
    if (peer.uid == model.document.local_uid) continue;
    auto index = NativeAt(text, peer.end);
    auto point = SendMessageW(hwnd_, EM_POSFROMCHAR, index, 0);
    int x = static_cast<short>(LOWORD(point)), y = static_cast<short>(HIWORD(point));
    if (point == -1 && index == text.size()) {
      RECT format{}; SendMessageW(hwnd_, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&format));
      auto line = SendMessageW(hwnd_, EM_LINEFROMCHAR, index, 0);
      auto begin = SendMessageW(hwnd_, EM_LINEINDEX, line, 0);
      auto extent = GetTabbedTextExtentW(dc, text.c_str() + begin, static_cast<int>(index - begin), 0, nullptr);
      x = format.left + LOWORD(extent);
      y = format.top + static_cast<int>(line - SendMessageW(hwnd_, EM_GETFIRSTVISIBLELINE, 0, 0)) * metrics.tmHeight;
    }
    if (x < 0 || y < 0 || y >= bounds.bottom) continue;
    unsigned hash = 0; for (unsigned char c : peer.uid) hash = hash * 33 + c;
    COLORREF colors[] = {RGB(158, 25, 87), RGB(0, 104, 112), RGB(62, 74, 170), RGB(153, 71, 0)};
    auto color = colors[hash % 4];
    auto pen = CreatePen(PS_SOLID, 2, color);
    auto old_pen = SelectObject(dc, pen);
    MoveToEx(dc, x, y, nullptr); LineTo(dc, x, y + metrics.tmHeight);
    SelectObject(dc, old_pen); DeleteObject(pen);
    auto label = Utf8ToWide(peer.name);
    SetTextColor(dc, color); SetBkMode(dc, OPAQUE); SetBkColor(dc, GetSysColor(COLOR_WINDOW));
    RECT tag{x + 3, y + static_cast<int>((collision++ % 2) * metrics.tmHeight), bounds.right - 3, bounds.bottom};
    DrawTextW(dc, label.c_str(), static_cast<int>(label.size()), &tag, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
  }
  SelectObject(dc, old_font);
}
LRESULT CALLBACK EditorWindowsPresenter::Subclass(HWND hwnd, UINT message, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR data) {
  auto& self = *reinterpret_cast<EditorWindowsPresenter*>(data);
  if ((message == WM_KEYDOWN && (GetKeyState(VK_CONTROL) & 0x8000) && (w == 'Z' || w == 'Y')) || message == WM_UNDO) {
    auto const& model = static_cast<EditorText const&>(*self.control);
    unsigned command = message != WM_UNDO && (w == 'Y' || (GetKeyState(VK_SHIFT) & 0x8000)) ? kRedo : kUndo;
    self.model_proxy->Invoke(model.owner.id(), &EditorUi::Action, command);
    return 0;
  }
  if (message == WM_CHAR && (w == 26 || w == 25)) return 0;
  auto result = DefSubclassProc(hwnd, message, w, l);
  if (message == WM_KEYUP || message == WM_LBUTTONUP || message == WM_SETFOCUS) self.SelectionChanged();
  if (message == WM_PAINT) { auto dc = GetDC(hwnd); self.PaintCarets(dc); ReleaseDC(hwnd, dc); }
  return result;
}
void EditorWindowsPresenter::OnUnload() {
  WinDesktopWindowPresenter::FromNativeWindow(GetParent(hwnd_))->UnregisterChildControl(hwnd_);
  accessible_.Clear(hwnd_);
  RemoveWindowSubclass(hwnd_, Subclass, 19);
  DestroyWindow(hwnd_); hwnd_ = nullptr;
}
}
