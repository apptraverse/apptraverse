#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include "client.h"
#include <algorithm>
#include <memory>

namespace {
HWND document, email, password, login, signup, status;
std::unique_ptr<note::Editor> editor;
bool updating{};
std::wstring Wide(std::string const& text) {
  std::wstring result(MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()));
  return result;
}
std::string Utf8(std::wstring const& text) {
  std::string result(WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr), '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()), nullptr, nullptr);
  return result;
}
std::wstring Value(HWND control) {
  std::wstring text(GetWindowTextLengthW(control) + 1, L'\0');
  text.resize(GetWindowTextW(control, text.data(), static_cast<int>(text.size())));
  return text;
}
void Refresh(HWND window) {
  auto auth = editor->NeedsLogin();
  for (auto control : {email, password, login, signup}) ShowWindow(control, auth ? SW_SHOW : SW_HIDE);
  SetWindowTextW(status, Wide(editor->Status()).c_str());
  std::wstring view;
  for (auto c : Wide(editor->Text())) {
    if (c == L'\n') view += L'\r';
    view += c;
  }
  if (Value(document) != view) {
    DWORD start{}, end{};
    SendMessageW(document, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    updating = true;
    SetWindowTextW(document, view.c_str());
    SendMessageW(document, EM_SETSEL, start, end);
    updating = false;
  }
  RECT rc{};
  GetClientRect(window, &rc);
  auto top = auth ? 48 : 14;
  MoveWindow(document, 14, top, (std::max)(0L, rc.right - 28), (std::max)(0L, rc.bottom - top - 36), TRUE);
  MoveWindow(status, 14, rc.bottom - 27, (std::max)(0L, rc.right - 28), 20, TRUE);
}
LRESULT CALLBACK Main(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  if (message == WM_CREATE) {
    auto control = [&](wchar_t const* klass, wchar_t const* label, DWORD style, int x, int width) {
      auto result = CreateWindowExW(0, klass, label, WS_CHILD | WS_VISIBLE | style, x, 12, width, 25,
                                    window, nullptr, GetModuleHandleW(nullptr), nullptr);
      SendMessageW(result, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
      return result;
    };
    email = control(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 14, 160);
    password = control(L"EDIT", L"", WS_BORDER | ES_PASSWORD | ES_AUTOHSCROLL, 180, 125);
    SendMessageW(email, 0x1501, 0, reinterpret_cast<LPARAM>(L"Email"));
    SendMessageW(password, 0x1501, 0, reinterpret_cast<LPARAM>(L"Password"));
    login = control(L"BUTTON", L"Sign in", 0, 312, 76);
    signup = control(L"BUTTON", L"Create account", 0, 396, 105);
    document = control(L"EDIT", L"", WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, 14, 500);
    status = control(L"STATIC", L"", 0, 14, 460);
    SetTimer(window, 1, 30, nullptr);
    Refresh(window);
    return 0;
  }
  if (message == WM_TIMER && document) {
    editor->Tick();
    Refresh(window);
    return 0;
  }
  if (message == WM_SIZE && document) { Refresh(window); return 0; }
  if (message == WM_COMMAND) {
    auto sender = reinterpret_cast<HWND>(lparam);
    if (sender && (sender == login || sender == signup) && HIWORD(wparam) == BN_CLICKED) {
      editor->Authenticate(sender == signup, Utf8(Value(email)), Utf8(Value(password)));
      SetWindowTextW(password, L"");
      return 0;
    }
    if (sender && sender == document && HIWORD(wparam) == EN_CHANGE && !updating) {
      auto text = Value(document);
      std::erase(text, L'\r');
      if (!editor->Edit(Utf8(text))) Refresh(window);
      return 0;
    }
  }
  if (message == WM_DESTROY) { KillTimer(window, 1); PostQuitMessage(0); return 0; }
  return DefWindowProcW(window, message, wparam, lparam);
}
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
  int count{};
  auto args = CommandLineToArgvW(GetCommandLineW(), &count);
  if (!args) return 2;
  std::wstring endpoint = count > 1 ? args[1] : Wide(SIMPLENOTE_ENDPOINT);
  std::string address = Utf8(endpoint);
  auto app = count > 3 ? Utf8(args[3]) : std::string{"simplenote"};
  wchar_t appdata[32768];
  DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", appdata, 32768);
  note::fs::path path = count > 2 ? note::fs::path{args[2]} :
      (size && size < 32768 ? note::fs::path{appdata} / "SimpleNote" / app : note::fs::path{});
  LocalFree(args);
  if (address.size() != 36 || path.empty() || !note::Identifier(app)) {
    MessageBoxW(nullptr, L"Configure an Æthernet service UID and a local profile.", L"SimpleNote", MB_OK);
    return 2;
  }
  editor = std::make_unique<note::Editor>(path, address, app, "windows", SIMPLENOTE_VERSION);
  WNDCLASSW wc{};
  wc.lpfnWndProc = Main;
  wc.hInstance = instance;
  wc.hCursor = LoadCursor(nullptr, IDC_IBEAM);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = L"SimpleNote";
  RegisterClassW(&wc);
  auto window = CreateWindowW(wc.lpszClassName, L"SimpleNote", WS_OVERLAPPEDWINDOW,
                              CW_USEDEFAULT, CW_USEDEFAULT, 620, 430,
                              nullptr, nullptr, instance, nullptr);
  if (!window) return 2;
  ShowWindow(window, show);
  MSG message;
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
  return 0;
}
