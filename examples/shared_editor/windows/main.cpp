#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <filesystem>
#include <cwctype>
#include <memory>
#include <cstdlib>
#include <cstring>
#include "../update_lab/wire.h"
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_application_message_host.h"
#include "apptraverse/platform/windows/win_presentation_host.h"
#include "apptraverse/platform/windows/win_ui_utf8.h"
#include "editor_windows_presenter.h"
#include "editor_ui_session.h"
namespace gui = apptraverse::example::shared_editor::gui;
namespace {
bool CopyInvitation(HWND owner,std::string const& value){
  if(value.empty()||!OpenClipboard(owner))return false;
  auto text=apptraverse::ui::windows::Utf8ToWide(value);auto bytes=(text.size()+1)*sizeof(wchar_t);
  auto memory=GlobalAlloc(GMEM_MOVEABLE,bytes);auto* data=memory?GlobalLock(memory):nullptr;bool copied=false;
  if(data){std::memcpy(data,text.c_str(),bytes);GlobalUnlock(memory);copied=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,memory);}
  if(!copied&&memory)GlobalFree(memory);CloseClipboard();return copied;
}
}
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  gui::EnsureUiRegistration();
  gui::ConfigureWindowsUi();
  int count{};
  auto** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
  if (!arguments) apptraverse::FatalWin32("Editor arguments", GetLastError());
  bool host = true, valid = true,suppress_health=false;
  std::wstring name = L"Host", invited, accounts, mailbox,provider,health_token;
  std::filesystem::path profile, supply,installation,store,health_file,google_python,google_helper;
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
    else if(argument==L"--google-python"&&i+1<count)google_python=std::filesystem::absolute(arguments[++i]);
    else if(argument==L"--google-helper"&&i+1<count)google_helper=std::filesystem::absolute(arguments[++i]);
    else if (argument == L"--profile" && i + 1 < count) profile = arguments[++i];
    else if (argument == L"--install" && i + 1 < count) installation = arguments[++i];
    else if ((argument == L"--store"||argument==L"--update-store") && i + 1 < count) store = arguments[++i];
    else if ((argument == L"--provider"||argument==L"--update-provider") && i + 1 < count) provider = arguments[++i];
    else if (argument == L"--health-file" && i + 1 < count) health_file = arguments[++i];
    else if (argument == L"--health-token" && i + 1 < count) health_token = arguments[++i];
    else if (argument == L"--app" && i + 1 < count) valid = std::wstring{arguments[++i]}==L"shared-editor";
    else if (argument == L"--suppress-health") suppress_health=true;
    else if (argument == L"--no-action") {}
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
  bool stopping{},icon_set{},health_sent{};
  bool updates_configured=!installation.empty()||!store.empty()||!provider.empty();
  int exit_code{};
  std::uint64_t copied{};
  std::function<void()> stop;
  auto refresh = [&] {
    if(!session||stopping||!session->ApplyPublication(&presentation))return;
    auto* root=session->Mirror();
    if(root->copy_request!=copied){
      copied=root->copy_request;bool ok=CopyInvitation(presentation.notify_hwnd,session->PrivateInvitation());
      session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::ClipboardResult,ok);
    }
    if(!icon_set){
      auto window=static_cast<HWND>(root->presenter->NativeChildParentHandle());
      for(auto size:{ICON_BIG,ICON_SMALL}){
        int width=GetSystemMetrics(size==ICON_BIG?SM_CXICON:SM_CXSMICON),height=GetSystemMetrics(size==ICON_BIG?SM_CYICON:SM_CYSMICON);
        auto icon=LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),IMAGE_ICON,width,height,LR_SHARED);
        if(!icon)apptraverse::FatalWin32("Load editor application icon",GetLastError());
        SendMessageW(window,WM_SETICON,size,reinterpret_cast<LPARAM>(icon));
      }icon_set=true;
    }
    if(!suppress_health&&!health_sent&&!health_file.empty()&&(!updates_configured||root->update.ready)){
      auto token=apptraverse::ui::windows::WideToUtf8(health_token);
      bool saved=update_lab::AtomicWrite(health_file,update_lab::Bytes{token.begin(),token.end()});
      if(!saved){exit_code=1;stop();return;}health_sent=true;
    }
    if(root->update.restart_required){exit_code=42;stop();}
  };
  stop = [&] {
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
  session->SetExecutableRevision(APPTRAVERSE_EDITOR_EXECUTABLE_VERSION);
  if(!google_python.empty()||!google_helper.empty())session->ConfigureGoogle({{},google_python,google_helper});
  if(accounts.empty())if(auto value=std::getenv("APPTRAVERSE_EDITOR_ACCOUNTS_UID"))accounts=apptraverse::ui::windows::Utf8ToWide(value);
  if(mailbox.empty())if(auto value=std::getenv("APPTRAVERSE_EDITOR_MAILBOX_UID"))mailbox=apptraverse::ui::windows::Utf8ToWide(value);
  if(!accounts.empty())session->ConfigureAccounts(apptraverse::ui::windows::WideToUtf8(accounts));
  if(!mailbox.empty())session->ConfigureMailbox(apptraverse::ui::windows::WideToUtf8(mailbox));
  if(updates_configured)session->ConfigureUpdates({profile,installation,store,apptraverse::ui::windows::WideToUtf8(provider),APPTRAVERSE_EDITOR_EXECUTABLE_VERSION});
  messages.StartModelThread([&] {
    session->Start();
    WaitForSingleObject(stopped, INFINITE);
  });
  messages.PumpUntilModelDone(stop);
  messages.JoinModelThread();
  CloseHandle(stopped);
  CloseHandle(profile_lock);
  return exit_code;
}
