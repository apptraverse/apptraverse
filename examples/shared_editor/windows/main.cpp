#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <filesystem>
#include <cwctype>
#include <memory>
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_application_message_host.h"
#include "apptraverse/platform/windows/win_presentation_host.h"
#include "apptraverse/platform/windows/win_ui_utf8.h"
#include "editor_windows_presenter.h"
#include "editor_ui_session.h"
namespace gui = apptraverse::example::shared_editor::gui;
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  gui::EnsureUiRegistration();
  gui::ConfigureWindowsUi();
  int count{};
  auto** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
  if (!arguments) apptraverse::FatalWin32("Editor arguments", GetLastError());
  bool host = true, valid = true;
  std::wstring name = L"Host", invited, accounts, mailbox;
  std::filesystem::path profile, supply;
  for (int i = 1; i < count; ++i) {
    std::wstring argument = arguments[i];
    if (argument == L"--host") host = true;
    else if (argument == L"--client") {
      host = false;
      if (name == L"Host") name = L"Editor";
      if (i + 1 < count && std::wstring{arguments[i + 1]}.find(L"--") != 0) invited = arguments[++i];
    } else if (argument == L"--name" && i + 1 < count) name = arguments[++i];
    else if (argument == L"--accounts-service" && i + 1 < count) accounts = arguments[++i];
    else if (argument == L"--mailbox-service" && i + 1 < count) mailbox = arguments[++i];
    else if (argument == L"--profile" && i + 1 < count) profile = arguments[++i];
    else if (argument == L"--distill-only" && i + 1 < count) supply = arguments[++i];
    else valid = false;
  }
  LocalFree(arguments);
  if (!valid) {
    MessageBoxW(nullptr, L"shared_editor.exe [--host | --client [HOST-ID]] [--name NAME] [--profile PATH]", L"SharedNode Editor", MB_OK);
    return 1;
  }
#ifdef APPTRAVERSE_EDITOR_UI_PRODUCER
  if (!supply.empty()) return gui::ExportUiSupply(supply);
#else
  if (!supply.empty()) return 1;
#endif
  if (profile.empty()) {
    PWSTR base{};
    auto result = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &base);
    if (FAILED(result)) return 1;
    profile = std::filesystem::path{base} / L"AppTraverse" / L"SharedNodeEditor" / (host ? L"host" : L"client");
    CoTaskMemFree(base);
  }
  std::error_code error;
  profile = std::filesystem::absolute(profile, error).lexically_normal();
  if (error) return 1;
  std::uint64_t hash = 14695981039346656037ULL;
  for (auto c : profile.wstring()) { hash ^= static_cast<std::uint64_t>(towlower(c)); hash *= 1099511628211ULL; }
  auto mutex_name = L"Local\\AppTraverseSharedEditor-" + std::to_wstring(hash);
  auto profile_lock = CreateMutexW(nullptr, TRUE, mutex_name.c_str());
  if (!profile_lock) apptraverse::FatalWin32("Editor profile lock", GetLastError());
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    MessageBoxW(nullptr, L"This editor profile is already open. Choose a separate --profile for each participant.", L"SharedNode Editor", MB_OK);
    CloseHandle(profile_lock);
    return 1;
  }
  auto stopped = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!stopped) apptraverse::FatalWin32("Editor stop event", GetLastError());
  std::unique_ptr<gui::Session> session;
  apptraverse::ui::windows::WinPresentationHost presentation;
  bool stopping{};
  auto refresh = [&] { if (session && !stopping) session->ApplyPublication(&presentation); };
  auto stop = [&] {
    if (stopping) return;
    stopping = true;
    session->Stop();
    SetEvent(stopped);
  };
  apptraverse::windows::WinApplicationMessageHost messages{refresh, refresh, stop};
  presentation.notify_hwnd = messages.notify_hwnd();
  presentation.opaque = &stop;
  presentation.on_desktop_window_user_close = [](void* context, ae::Obj*) { (*static_cast<decltype(stop)*>(context))(); };
  session = std::make_unique<gui::Session>(profile,
      apptraverse::ui::windows::WideToUtf8(name), host,
      apptraverse::ui::windows::WideToUtf8(invited), [&] {
        messages.NotifyPublished(apptraverse::ApplicationPublicationKind::Incremental);
      });
  if(accounts.empty())if(auto value=std::getenv("APPTRAVERSE_EDITOR_ACCOUNTS_UID"))accounts=apptraverse::ui::windows::Utf8ToWide(value);
  if(mailbox.empty())if(auto value=std::getenv("APPTRAVERSE_EDITOR_MAILBOX_UID"))mailbox=apptraverse::ui::windows::Utf8ToWide(value);
  if(!accounts.empty())session->ConfigureAccounts(apptraverse::ui::windows::WideToUtf8(accounts));
  if(!mailbox.empty())session->ConfigureMailbox(apptraverse::ui::windows::WideToUtf8(mailbox));
  messages.StartModelThread([&] {
    session->Start();
    WaitForSingleObject(stopped, INFINITE);
  });
  messages.PumpUntilModelDone(stop);
  messages.JoinModelThread();
  CloseHandle(stopped);
  CloseHandle(profile_lock);
  return 0;
}
