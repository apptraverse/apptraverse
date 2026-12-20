#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <cstring>
#include <deque>
#include <filesystem>
#include <mutex>
#include <optional>
#include <utility>

#include "apptraverse/desktop_profile.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_application_host.h"
#include "apptraverse/platform/windows/win_ui_environment.h"
#include "apptraverse/platform/windows/win_ui_utf8.h"
#include "apptraverse/single_file_user_storage.h"
#include "termemo_supply.h"
#include "windows_controls.h"

namespace apptraverse::example::termemo {
namespace {

constexpr UINT kNativeAction = WM_APP + 54;
constexpr UINT_PTR kActionSubclass = 6101;
using ::Microsoft::WRL::ComPtr;

struct ComApartment {
  HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  ~ComApartment() { if (SUCCEEDED(result)) CoUninitialize(); }
};

bool CopyText(HWND owner, std::string const& text) {
  auto const wide = ui::windows::Utf8ToWide(text);
  std::size_t const bytes = (wide.size() + 1) * sizeof(wchar_t);
  HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
  if (!memory) return false;
  auto* target = GlobalLock(memory);
  if (!target) {
    GlobalFree(memory);
    return false;
  }
  std::memcpy(target, wide.c_str(), bytes);
  GlobalUnlock(memory);
  if (!OpenClipboard(owner)) {
    GlobalFree(memory);
    return false;
  }
  bool const copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory);
  CloseClipboard();
  if (!copied) GlobalFree(memory);
  return copied;
}

std::optional<std::wstring> ChooseFolder(HWND owner) {
  ComPtr<IFileOpenDialog> dialog;
  HRESULT hr = CoCreateInstance(__uuidof(FileOpenDialog), nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(dialog.GetAddressOf()));
  DWORD options = 0;
  if (SUCCEEDED(hr)) hr = dialog->GetOptions(&options);
  if (SUCCEEDED(hr)) hr = dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
  if (SUCCEEDED(hr)) hr = dialog->SetTitle(L"Choose a command workspace");
  if (SUCCEEDED(hr)) hr = dialog->Show(owner);
  if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return std::nullopt;
  ComPtr<IShellItem> item;
  if (SUCCEEDED(hr)) hr = dialog->GetResult(item.GetAddressOf());
  PWSTR selected = nullptr;
  if (SUCCEEDED(hr)) hr = item->GetDisplayName(SIGDN_FILESYSPATH, &selected);
  if (FAILED(hr)) {
    MessageBoxW(owner, L"Windows could not read the selected folder.",
                L"Command Library", MB_OK | MB_ICONERROR);
    return std::nullopt;
  }
  std::wstring path{selected};
  CoTaskMemFree(selected);
  return path;
}

// App-owned shell effects are delivered to the native UI thread. Only a
// chosen path or a focus observation goes back to the model.
class NativeActions {
 public:
  explicit NativeActions(ModelObjectProxy& proxy) : proxy_{proxy} {}

  void Bind(HWND window, ae::ObjId catalog) {
    if (!SetWindowSubclass(window, Procedure, kActionSubclass,
                          reinterpret_cast<DWORD_PTR>(this))) {
      FatalWin32("SetWindowSubclass Command Library shell", GetLastError());
    }
    std::scoped_lock lock{mutex_};
    window_ = window;
    catalog_ = catalog;
  }

  void Choose() { Enqueue({Kind::ChooseFolder, {}}); }
  void Copy(std::string const& text) { Enqueue({Kind::CopyText, text}); }
  void ConfirmDelete(std::string const& key) { Enqueue({Kind::DeleteEntry, key}); }

 private:
  enum class Kind { ChooseFolder, CopyText, DeleteEntry };
  struct Action {
    Kind kind;
    std::string data;
  };

  void Enqueue(Action action) {
    std::scoped_lock lock{mutex_};
    if (!window_) return;
    queue_.push_back(std::move(action));
    if (!PostMessageW(window_, kNativeAction, 0, 0)) queue_.pop_back();
  }

  void Dispatch(HWND window) {
    std::deque<Action> batch;
    {
      std::scoped_lock lock{mutex_};
      queue_.swap(batch);
    }
    for (auto const& action : batch) {
      switch (action.kind) {
        case Kind::CopyText:
          if (!CopyText(window, action.data)) {
            MessageBoxW(window, L"The clipboard is unavailable.",
                        L"Command Library", MB_OK | MB_ICONERROR);
          }
          break;
        case Kind::ChooseFolder:
          if (auto path = ChooseFolder(window)) {
            proxy_.EnqueueModelWork(
                [catalog = catalog_, path = ui::windows::WideToUtf8(*path)](ae::Domain& domain) {
                  domain.Find(catalog).as<CatalogState>()->OpenWorkspace(path);
                });
          }
          break;
        case Kind::DeleteEntry:
          if (MessageBoxW(window, L"Delete the selected command file?",
                         L"Command Library", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES) {
            proxy_.EnqueueModelWork(
                [catalog = catalog_, key = action.data](ae::Domain& domain) {
                  auto& state = *domain.Find(catalog).as<CatalogState>();
                  if (state.View().selected == key && state.View().can_delete) state.Delete();
                });
          }
          break;
      }
    }
  }

  static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM word,
      LPARAM parameter, UINT_PTR, DWORD_PTR data) {
    auto& self = *reinterpret_cast<NativeActions*>(data);
    if (message == kNativeAction) {
      self.Dispatch(window);
      return 0;
    }
    if (message == WM_ACTIVATEAPP && word) {
      self.proxy_.Invoke(self.catalog_, &CatalogState::Refresh);
    }
    if (message == WM_NCDESTROY) {
      RemoveWindowSubclass(window, Procedure, kActionSubclass);
      std::scoped_lock lock{self.mutex_};
      self.window_ = nullptr;
      self.queue_.clear();
    }
    return DefSubclassProc(window, message, word, parameter);
  }

  ModelObjectProxy& proxy_;
  std::mutex mutex_;
  HWND window_{nullptr};
  ae::ObjId catalog_{};
  std::deque<Action> queue_;
};

bool ValidLocalState(ae::RamDomainStorage const& storage) {
  if (storage.state.empty()) return storage.object_scopes.empty();
  auto const found = storage.state.find(kCatalogStateId);
  if (found == storage.state.end() || !found->second) return false;
  auto const layer = found->second->find(CatalogState::kClassId);
  return layer != found->second->end() && layer->second.size() == 1 &&
      layer->second.contains(0);
}

template <class T>
bool SaveOwner(ae::ObjPtr<T> const& owner) {
  ae::DomainGraph graph{owner.domain()};
  auto const saved = graph.SaveRoot(owner.cached(), owner.id());
  return !saved.IsErr();
}

int RunModel(DesktopProfileDirectories const& profile, ApplicationModelRuntime& runtime,
    ApplicationPublishedCallback publish, ui::UiDeviceEnvironment environment,
    NativeActions& actions) {
  ae::RamDomainStorage user, local;
  if (!LoadUserStorageFile(local, profile.local) || !ValidLocalState(local)) {
    WriteFatalStderr("Command Library could not read its S0 device profile\n");
    return 1;
  }
  ApplicationModelSessionHooks<WindowsCatalog> hooks;
  hooks.prepare = [&](WindowsCatalog& root) {
    auto default_workspace = ui::windows::WideToUtf8((profile.local / "workspace").wstring());
    root.Prepare(std::move(environment), std::move(default_workspace),
                 [&] { actions.Choose(); }, [&](auto const& text) { actions.Copy(text); },
                 [&](auto const& selected) { actions.ConfirmDelete(selected); });
  };
  hooks.persist = [&](WindowsCatalog& root) {
    if (root.catalog->Finish() != 0) return 1;
    auto const& device = root.window->device_state;
    device->SetJournalRetentionPolicy({.max_events = 0});
    device->CompactJournal(SystemUtcMicros());
    if (!SaveOwner(root.catalog) || !SaveOwner(device) ||
        !SaveUserStorageFile(local, profile.local)) {
      WriteFatalStderr("Command Library could not save its device profile\n");
      return 1;
    }
    return 0;
  };
  return RunEmbeddedApplicationModelSession(user, local, embedded_distilled::termemo::kEmbeddedGraph,
                                           runtime, std::move(publish), hooks);
}

int RunWindowsCatalog(DesktopProfileDirectories const& profile) {
  ui::windows::EnsureWinProcessDpiAwareness();
  auto environment = ui::windows::WinUiEnvironment{nullptr}.snapshot();
  ApplicationModelRuntime runtime;
  ModelObjectProxy proxy{[&](auto work) { runtime.Post(std::move(work)); }};
  NativeActions actions{proxy};
  int status = 1;
  windows::WinApplicationHostCallbacks hooks;
  hooks.run_model = [&](auto publish) {
    status = RunModel(profile, runtime, std::move(publish), std::move(environment), actions);
  };
  hooks.request_stop = [&] { runtime.RequestStop(); };
  hooks.on_desktop_window_close = [&](auto&, auto&, auto&) { runtime.RequestStop(); };
  hooks.after_initial = [&](ae::Obj& root) {
    auto& mirror = static_cast<WindowsCatalog&>(root);
    auto const window = static_cast<HWND>(mirror.window->presenter->NativeChildParentHandle());
    actions.Bind(window, mirror.catalog.id());
  };
  windows::WinApplicationHost application(runtime,
      {L"AppTraverseCommandLibraryLoading", L"Command Library", L"Opening Command Library",
       180, 180, 340, 96}, std::move(hooks));
  application.Run();
  return status;
}

}  // namespace
}  // namespace apptraverse::example::termemo

int main() {
  using namespace apptraverse;
  using namespace apptraverse::example::termemo;
  ComApartment com;
  if (FAILED(com.result)) {
    MessageBoxW(nullptr, L"Could not initialize Windows desktop services.",
                L"Command Library", MB_OK | MB_ICONERROR);
    return 1;
  }
  RegisterWindowsCatalogTypes();
  auto profile = ResolveDesktopProfile(kCatalogProfileName);
  if (!profile) {
    MessageBoxW(nullptr, L"Could not resolve the Windows application data directory.",
                L"Command Library", MB_OK | MB_ICONERROR);
    return 1;
  }
  int const result = RunWindowsCatalog(*profile);
  if (result != 0) {
    MessageBoxW(nullptr, L"Could not open or save the local profile. Existing files were kept.",
                L"Command Library", MB_OK | MB_ICONERROR);
  }
  return result;
}
