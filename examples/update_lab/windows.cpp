#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include "session.h"
#include "native_view.h"
#include "apptraverse/platform/windows/win_ui_environment.h"
#include "apptraverse/platform/windows/win_ui_text_control_presenter.h"
#include "apptraverse/platform/windows/win_ui_utf8.h"
#include <array>
#include <cmath>
#include <algorithm>
namespace update_lab {
namespace {
namespace win = apptraverse::ui::windows;
using win::Utf8ToWide;
using win::WideToUtf8;
constexpr UINT kWindowDpiChanged = 0x02E0;  // WM_DPICHANGED on Windows newer than Win7.
enum {
  LanguageList = 101, ReleaseList, NoteEdit, SaveNote, Add, SlowControl, Bad, ExportUser, ImportUser,
  CheckUpdateButton, DataUpdateButton, ExeUpdateButton, PauseDownloadButton, TextureQualityButton
};
struct ListDisplay {
  std::vector<std::string> rows;
  int selection{-1};
};
class Window {
 public:
  using Slot = ControlSlot;
  Options const& options;
  apptraverse::ApplicationModelRuntime runtime;
  apptraverse::ModelObjectProxy proxy{[this](auto work) { runtime.Post(std::move(work)); }};
  std::unique_ptr<apptraverse::ApplicationUiSession> ui;
  std::thread model;
  int result{1};
  HWND window{}, greeting{}, language_label{}, release_label{}, note_label{}, note{}, languages{}, releases{}, clones{}, progress{}, status{}, slow{}, save{}, add{}, bad{}, export_button{}, import_button{};
  HWND installed{}, offer{}, refresh{}, update_data{}, update_exe{}, pause_download{};
  HWND texture_quality{};
  bool texture_quality_visible{};
  std::array<HWND, static_cast<std::size_t>(Slot::TextureQuality) + 1> controls{};
  std::array<RECT, static_cast<std::size_t>(Slot::TextureQuality) + 1> frames{};
  std::unique_ptr<win::WinUiEnvironment> environment;
  win::WinAccessibleName language_name, release_name, note_name, clone_name, progress_name;
  ListDisplay language_rows, release_rows, clone_rows;
  std::string published_note;
  HWND artwork{}, localized_artwork{};
  HBITMAP artwork_bitmap{}, localized_artwork_bitmap{};
  std::string artwork_path, localized_artwork_path;
  bool initialized{false}, rendering{false}, smoke_started{false}, saw_language_progress{false};
  bool smoke_pause_requested{}, smoke_pause_seen{};
  unsigned dpi{96};
  explicit Window(Options const& value) : options{value} {}
  bool Lifecycle() const { return !options.app.empty(); }
  int Scale(int value) const { return MulDiv(value, static_cast<int>(dpi), 96); }
  POINT MinimumFrame() const {
    bool artwork_visible = !artwork_path.empty() || !localized_artwork_path.empty();
    return {Scale(Lifecycle() ? 580 : 650),
        Scale((Lifecycle() ? 465 : 585) + (artwork_visible ? 96 : 0) + (texture_quality_visible ? 40 : 0))};
  }
  void Send(Command c) { proxy.Invoke(kViewId, &LabView::Submit, std::move(c)); }
  HWND Control(Slot slot, wchar_t const* type, unsigned style = 0, int id = 0) {
    HWND c = CreateWindowExW(type == WC_LISTBOXW || type == WC_EDITW ? WS_EX_CLIENTEDGE : 0,
        type, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 1, 1, window,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (!c) Fail("native control creation failed");
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(environment->font()), TRUE);
    return controls[static_cast<std::size_t>(slot)] = c;
  }
  void Text(HWND control, std::string const& text) {
    auto value = Utf8ToWide(text);
    auto length = GetWindowTextLengthW(control);
    if (value.size() == static_cast<std::size_t>(length)) {
      std::wstring current(length + 1, L'\0');
      current.resize(GetWindowTextW(control, current.data(), length + 1));
      if (current == value) return;
    }
    SetWindowTextW(control, value.c_str());
  }
  void RefreshEnvironment() {
    environment->Refresh();
    dpi = win::GetWinWindowDpi(window);
    for (auto control : controls)
      if (control) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(environment->font()), TRUE);
    InvalidateRect(window, nullptr, TRUE);
    Layout();
  }
  void Layout() {
    RECT rect{};
    GetClientRect(window, &rect);
    if (!ui || rect.right == 0 || rect.bottom == 0) return;
    auto const& root = static_cast<LabView const&>(ui->root()).layout;
    std::vector<apptraverse::ui::UiLayoutMeasurement> measurements;
    for (std::uint32_t slot = 1; slot < controls.size(); ++slot) {
      auto control = controls[slot];
      if (!control) continue;
      auto& measurement = measurements.emplace_back();
      measurement.control_id = slot;
      wchar_t kind[16]{};
      GetClassNameW(control, kind, 16);
      if (lstrcmpiW(kind, WC_BUTTONW) != 0) continue;
      auto length = GetWindowTextLengthW(control);
      std::wstring text(length + 1, L'\0');
      GetWindowTextW(control, text.data(), static_cast<int>(text.size()));
      HDC dc = GetDC(control);
      auto previous = SelectObject(dc, environment->font());
      SIZE extent{};
      GetTextExtentPoint32W(dc, text.data(), length, &extent);
      SelectObject(dc, previous);
      ReleaseDC(control, dc);
      measurement.min_width = measurement.preferred_width = extent.cx * 96.0 / dpi + 26;
      measurement.min_height = measurement.preferred_height = extent.cy * 96.0 / dpi + 10;
    }
    auto result = apptraverse::ui::ComputeUiConstraintLayout(
        root, rect.right * 96.0 / dpi, rect.bottom * 96.0 / dpi, measurements);
    if (!result.valid) Fail(result.error);
    for (auto const& item : result.controls) {
      auto pixels = [&](double value) { return static_cast<int>(std::lround(value * dpi / 96)); };
      auto left = pixels(item.x);
      auto top = pixels(item.y);
      RECT next{left, top, pixels(item.x + item.width), pixels(item.y + item.height)};
      if (!EqualRect(&frames[item.control_id], &next)) {
        frames[item.control_id] = next;
        MoveWindow(controls[item.control_id], left, top, next.right - left, next.bottom - top, TRUE);
      }
    }
    ShowWindow(artwork, artwork_path.empty() ? SW_HIDE : SW_SHOWNA);
    ShowWindow(localized_artwork, localized_artwork_path.empty() ? SW_HIDE : SW_SHOWNA);
    ShowWindow(texture_quality, texture_quality_visible ? SW_SHOWNA : SW_HIDE);
  }
  void Create() {
    environment = std::make_unique<win::WinUiEnvironment>(window);
    dpi = win::GetWinWindowDpi(window);
    greeting = Control(Slot::Greeting, WC_STATICW);
    if (Lifecycle()) installed = Control(Slot::Installed, WC_STATICW);
    artwork = Control(Slot::Artwork, WC_STATICW, SS_BITMAP | SS_CENTERIMAGE);
    localized_artwork = Control(Slot::LocalizedArtwork, WC_STATICW, SS_BITMAP | SS_CENTERIMAGE);
    texture_quality = Control(Slot::TextureQuality, WC_BUTTONW, BS_PUSHBUTTON | WS_TABSTOP, TextureQualityButton);
    language_label = Control(Slot::LanguageLabel, WC_STATICW);
    languages = Control(Slot::Languages, WC_LISTBOXW, LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_TABSTOP, LanguageList);
    release_label = Control(Slot::ReleaseLabel, WC_STATICW);
    releases = Control(Slot::Releases, WC_LISTBOXW, LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_TABSTOP, ReleaseList);
    if (Lifecycle()) {
      refresh = Control(Slot::Refresh, WC_BUTTONW, BS_PUSHBUTTON | WS_TABSTOP, CheckUpdateButton);
      offer = Control(Slot::Offer, WC_STATICW);
      update_data = Control(Slot::UpdateData, WC_BUTTONW, BS_PUSHBUTTON | WS_TABSTOP, DataUpdateButton);
      update_exe = Control(Slot::UpdateExe, WC_BUTTONW, BS_PUSHBUTTON | WS_TABSTOP, ExeUpdateButton);
    } else {
      note_label = Control(Slot::NoteLabel, WC_STATICW);
      note = Control(Slot::Note, WC_EDITW, ES_AUTOHSCROLL | WS_TABSTOP, NoteEdit);
      save = Control(Slot::SaveNote, WC_BUTTONW, BS_PUSHBUTTON | WS_TABSTOP, SaveNote);
      clones = Control(Slot::Clones, WC_LISTBOXW, LBS_NOSEL | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_TABSTOP);
      add = Control(Slot::AddClone, WC_BUTTONW, BS_PUSHBUTTON | WS_TABSTOP, Add);
      slow = Control(Slot::Slow, WC_BUTTONW, BS_AUTOCHECKBOX | WS_TABSTOP, SlowControl);
    }
    progress = Control(Slot::Progress, PROGRESS_CLASSW);
    pause_download = Control(Slot::Pause, WC_BUTTONW, BS_PUSHBUTTON | WS_TABSTOP, PauseDownloadButton);
    status = Control(Slot::Status, WC_STATICW);
    if (!Lifecycle()) {
      export_button = Control(Slot::Export, WC_BUTTONW, BS_PUSHBUTTON | WS_TABSTOP, ExportUser);
      import_button = Control(Slot::Import, WC_BUTTONW, BS_PUSHBUTTON | WS_TABSTOP, ImportUser);
      bad = Control(Slot::Broken, WC_BUTTONW, BS_PUSHBUTTON | WS_TABSTOP, Bad);
    }
    EnableWindow(pause_download, FALSE);
    Layout();
  }
  void RenderLifecycle(ViewData const& d, bool interactive) {
    auto display = DescribeLifecycle(d);
    Text(installed, display.installed);
    Text(refresh, display.refresh);
    Text(offer, display.offer);
    Text(update_data, display.update_data);
    Text(update_exe, display.update_exe);
    EnableWindow(refresh, interactive && display.ready);
    EnableWindow(update_data, interactive && display.data_available);
    EnableWindow(update_exe, interactive && display.exe_available);
  }
  void UpdateList(HWND control, ListDisplay& shown, std::vector<std::string> rows, int selection) {
    bool rows_changed = shown.rows != rows;
    if (rows_changed) {
      auto top = SendMessageW(control, LB_GETTOPINDEX, 0, 0);
      SendMessageW(control, LB_RESETCONTENT, 0, 0);
      for (auto const& row : rows) {
        auto text = Utf8ToWide(row);
        SendMessageW(control, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
      }
      if (top > 0 && static_cast<std::size_t>(top) < rows.size()) SendMessageW(control, LB_SETTOPINDEX, top, 0);
      shown.rows = std::move(rows);
    }
    // A progress publication must not overwrite a native selection already
    // in flight to CommandMessage. Apply changes to the published selection.
    if (rows_changed || shown.selection != selection) {
      shown.selection = selection;
      if (SendMessageW(control, LB_GETCURSEL, 0, 0) != selection)
        SendMessageW(control, LB_SETCURSEL, selection, 0);
    }
  }
  void WriteSmokeTree(ViewData const& d) {
    auto accessible_name = [](HWND control) {
      IAccessible* accessible{};
      auto result = AccessibleObjectFromWindow(control, OBJID_CLIENT, IID_PPV_ARGS(&accessible));
      if (FAILED(result)) Fail("native control accessibility object unavailable");
      VARIANT child{};
      child.vt = VT_I4;
      child.lVal = CHILDID_SELF;
      BSTR text{};
      result = accessible->get_accName(child, &text);
      accessible->Release();
      std::string name = SUCCEEDED(result) && text ? WideToUtf8({text, SysStringLen(text)}) : std::string{};
      SysFreeString(text);
      return name;
    };
    if (accessible_name(languages) != d.text[Language] || accessible_name(releases) != d.text[Version] ||
        (!Lifecycle() && accessible_name(note) != d.text[Note]))
      Fail("native accessible names differ from their localized labels");
    std::string tree;
    for (auto control : controls) {
      if (!control || !IsWindowVisible(control)) continue;
      wchar_t kind[64]{};
      GetClassNameW(control, kind, 64);
      RECT native_frame{};
      GetWindowRect(control, &native_frame);
      MapWindowPoints(nullptr, window, reinterpret_cast<POINT*>(&native_frame), 2);
      auto size = GetWindowTextLengthW(control);
      std::wstring caption(size + 1, L'\0');
      caption.resize(GetWindowTextW(control, caption.data(), size + 1));
      auto name = accessible_name(control);
      if (name.empty()) name = WideToUtf8(caption);
      tree += WideToUtf8(kind) + " " + std::to_string(native_frame.left) + "," + std::to_string(native_frame.top) +
          " " + std::to_string(native_frame.right - native_frame.left) + "x" +
          std::to_string(native_frame.bottom - native_frame.top) + " " + name + "\n";
    }
    if (!AtomicWrite(options.profile / "native-smoke.tree", Bytes{tree.begin(), tree.end()}))
      Fail("native acceptance tree write failed");
  }
  void Render() {
    auto bytes = runtime.TakePublishedCopyForUiApply();
    if (bytes.empty()) return;
    if (!ui) ui = std::make_unique<apptraverse::ApplicationUiSession>(bytes, nullptr, proxy, nullptr, false);
    else ui->ApplyStructural(bytes);
    runtime.NotifyPublicationConsumed();
    auto const& view = static_cast<LabView&>(ui->root()); auto const& d = view.data;
    rendering = true;
    Text(window, d.text[Title] + " · E" + std::to_string(d.executable) + " / R" + std::to_string(d.release));
    Text(greeting, d.ready ? d.text[Greeting] : d.text[Downloading]);
    auto picture = [&](HWND control, std::string const& path, std::string& previous, HBITMAP& bitmap) {
      if (path == previous) return;
      HBITMAP replacement{};
      if (!path.empty()) {
        replacement = static_cast<HBITMAP>(LoadImageW(nullptr, fs::u8path(path).c_str(), IMAGE_BITMAP,
            Scale(240), Scale(88), LR_LOADFROMFILE | LR_CREATEDIBSECTION));
        if (!replacement) Fail("prepared native bitmap could not be loaded");
      }
      SendMessageW(control, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(replacement));
      if (bitmap) DeleteObject(bitmap);
      bitmap = replacement; previous = path;
    };
    picture(artwork, d.artwork.bitmap, artwork_path, artwork_bitmap);
    picture(localized_artwork, d.artwork.localized_bitmap, localized_artwork_path, localized_artwork_bitmap);
    texture_quality_visible = !d.artwork.preset.empty();
    if (texture_quality_visible) Text(texture_quality, DescribeTextureQuality(d));
    EnableWindow(texture_quality, texture_quality_visible && !d.restarting);
    auto minimum = MinimumFrame();
    if (!initialized) {
      initialized = true;
      SetWindowPos(window, nullptr, Scale(d.x), Scale(d.y), std::max<long>(Scale(d.width), minimum.x),
                   std::max<long>(Scale(d.height), minimum.y), SWP_NOZORDER);
      Send({"initial", "", 0, 0, 0, 0});
    } else if (!IsIconic(window) && !IsZoomed(window)) {
      RECT frame{};
      GetWindowRect(window, &frame);
      auto width = frame.right - frame.left;
      auto height = frame.bottom - frame.top;
      if (width < minimum.x || height < minimum.y)
        SetWindowPos(window, nullptr, 0, 0, std::max(width, minimum.x), std::max(height, minimum.y),
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    Text(language_label, d.text[Language]); Text(release_label, d.text[Version]);
    language_name.Set(languages, d.text[Language]);
    release_name.Set(releases, d.text[Version]);
    if (!Lifecycle()) {
      Text(note_label, d.text[Note]);
      note_name.Set(note, d.text[Note]);
      clone_name.Set(clones, d.text[Clone]);
      if (published_note != d.note) {
        published_note = d.note;
        Text(note, d.note);
      }
      Text(save, d.text[ApplyNote]); Text(add, d.text[AddClone]); Text(slow, d.text[Slow]); Text(bad, d.text[Broken]);
      Text(export_button, d.text[Export]); Text(import_button, d.text[Import]);
      SendMessageW(slow, BM_SETCHECK, d.rate ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    std::vector<std::string> language_names, release_names;
    int language_selection = -1, release_selection = -1;
    for (std::size_t n = 0; n < d.languages.size(); ++n) {
      auto const& code = d.languages[n];
      language_names.push_back(LanguageName(code));
      if (code == d.language) language_selection = static_cast<int>(n);
    }
    for (std::size_t n = 0; n < d.distribution.releases.size(); ++n) {
      release_names.push_back("R" + std::to_string(d.distribution.releases[n]));
      if (d.distribution.releases[n] == d.release) release_selection = static_cast<int>(n);
    }
    UpdateList(languages, language_rows, std::move(language_names), language_selection);
    UpdateList(releases, release_rows, std::move(release_names), release_selection);
    if (!Lifecycle()) {
      std::vector<std::string> names;
      for (auto const& clone : d.clones) names.push_back(d.text[Clone] + " " + clone);
      UpdateList(clones, clone_rows, std::move(names), -1);
    }
    auto const& download = view.download->state;
    auto display = DescribeDownload(d, download, Lifecycle());
    progress_name.Set(progress, display.accessible_name);
    SendMessageW(progress, PBM_SETRANGE32, 0, 1000);
    SendMessageW(progress, PBM_SETPOS, display.total ? display.done * 1000 / display.total : 0, 0);
    Text(pause_download, display.pause);
    Text(status, display.status);
    EnableWindow(pause_download, display.pause_enabled);
    EnableWindow(languages, display.interactive && d.ready);
    EnableWindow(releases, display.interactive && d.ready);
    if (Lifecycle()) RenderLifecycle(d, display.interactive);
    Layout();
    rendering = false;
    AcknowledgeHealth(options, view);
    if (!options.snapshot_file.empty()) { auto json = InspectJson(view); if (!AtomicWrite(options.snapshot_file, Bytes{json.begin(), json.end()})) Fail("snapshot write failed"); }
    if (options.native_smoke && !smoke_started && d.commands_done) {
      smoke_started = true; SetTimer(window, 2, 100, nullptr);
    }
    if (options.native_smoke && smoke_started && download.phase == "progress" &&
        d.language == "en" && display.done > 0 && display.done < display.total && !smoke_pause_requested) {
      wchar_t actual[512]{};
      GetWindowTextW(greeting, actual, 512);
      saw_language_progress = std::wstring{actual} == Utf8ToWide(d.text[Greeting]) &&
          SendMessageW(languages, LB_GETCURSEL, 0, 0) == 0 && IsWindowEnabled(languages);
      smoke_pause_requested = true;
      PostMessageW(window, WM_COMMAND, MAKEWPARAM(PauseDownloadButton, BN_CLICKED), reinterpret_cast<LPARAM>(pause_download));
    }
    if (options.native_smoke && smoke_pause_requested && !smoke_pause_seen && download.phase == "paused") {
      smoke_pause_seen = IsWindowEnabled(pause_download) && IsWindowEnabled(languages) &&
          IsWindowEnabled(Lifecycle() ? refresh : add);
      if (!smoke_pause_seen) Fail("native pause disabled unrelated actions");
      if (!Lifecycle())
        PostMessageW(window, WM_COMMAND, MAKEWPARAM(Add, BN_CLICKED), reinterpret_cast<LPARAM>(add));
      PostMessageW(window, WM_COMMAND, MAKEWPARAM(PauseDownloadButton, BN_CLICKED), reinterpret_cast<LPARAM>(pause_download));
    }
    if (options.native_smoke && smoke_started && download.phase == "activated" &&
        d.language == "ru" && saw_language_progress && smoke_pause_seen &&
        (Lifecycle() || (d.clones.size() == 3 && d.rate == 65536))) {
      wchar_t actual[512]{}; GetWindowTextW(greeting, actual, 512);
      if (std::wstring{actual} != Utf8ToWide(d.text[Greeting]) || SendMessageW(languages, LB_GETCURSEL, 0, 0) != 1)
        Fail("native language presentation differs from the model publication");
      WriteSmokeTree(d);
      if (!AtomicWrite(options.profile / "native-smoke.ok", Bytes{'1'})) Fail("native acceptance marker write failed");
      PostMessageW(window, WM_CLOSE, 0, 0);
    }
    if (d.restarting) PostMessageW(window, WM_CLOSE, 0, 0);
  }
  void FileDialog(bool save_file) {
    wchar_t path[32768]{};
    auto const& view = static_cast<LabView&>(ui->root()).data;
    auto title = Utf8ToWide(view.text[save_file ? Export : Import]);
    OPENFILENAMEW dialog{}; dialog.lStructSize = sizeof dialog; dialog.hwndOwner = window;
    dialog.lpstrFilter = L"AppTraverse state (*.ats)\0*.ats\0\0"; dialog.lpstrFile = path; dialog.nMaxFile = 32768;
    dialog.lpstrTitle = title.c_str();
    dialog.lpstrDefExt = L"ats"; dialog.Flags = OFN_NOCHANGEDIR | (save_file ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (save_file ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog))
      Send({save_file ? "export" : "import", WideToUtf8(path), 0, 0, 0, 0});
  }
  void CommandMessage(WPARAM parameter) {
    if (rendering || !ui) return;
    auto const& d = static_cast<LabView&>(ui->root()).data;
    unsigned id = LOWORD(parameter), event = HIWORD(parameter);
    if (id == LanguageList && event == LBN_SELCHANGE) {
      auto n = SendMessageW(languages, LB_GETCURSEL, 0, 0);
      if (n >= 0 && static_cast<std::size_t>(n) < d.languages.size()) Send({"language", d.languages[n], 0, 0, 0, 0});
      for (std::size_t i=0;i<d.languages.size();++i) if(d.languages[i]==d.language) SendMessageW(languages,LB_SETCURSEL,i,0);
    } else if (id == ReleaseList && event == LBN_SELCHANGE) {
      auto n = SendMessageW(releases, LB_GETCURSEL, 0, 0);
      if (n >= 0 && static_cast<std::size_t>(n) < d.distribution.releases.size()) {
        auto release = d.distribution.releases[n];
        if (release != d.release) Send({"release", "", static_cast<int>(release), 0, 0, 0});
      }
      auto current = std::find(d.distribution.releases.begin(), d.distribution.releases.end(), d.release);
      SendMessageW(releases, LB_SETCURSEL, current == d.distribution.releases.end() ? -1 :
          current - d.distribution.releases.begin(), 0);
    }
    else if (id == PauseDownloadButton) Send({"pause-download", "", 0, 0, 0, 0});
    else if (id == CheckUpdateButton) Send({"refresh", "", 0, 0, 0, 0});
    else if (id == TextureQualityButton) Send({"texture-quality", "", 0, 0, 0, 0});
    else if (id == DataUpdateButton) Send({"update-data", "", 0, 0, 0, 0});
    else if (id == ExeUpdateButton) Send({"update-executable", "", 0, 0, 0, 0});
    else if (id == SaveNote) { int n = GetWindowTextLengthW(note); std::wstring value(n + 1, 0); GetWindowTextW(note, value.data(), n + 1); value.resize(n); Send({"note", WideToUtf8(value), 0, 0, 0, 0}); }
    else if (id == Add) Send({"clone", "", 0, 0, 0, 0});
    else if (id == SlowControl) Send({"rate", "", SendMessageW(slow, BM_GETCHECK, 0, 0) == BST_CHECKED ? 65536 : 0, 0, 0, 0});
    else if (id == Bad) Send({"broken", "", 0, 0, 0, 0});
    else if (id == ExportUser) FileDialog(true);
    else if (id == ImportUser) FileDialog(false);
  }
  static LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    auto self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
      self = static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
      self->window = hwnd; SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (!self) return DefWindowProcW(hwnd, msg, w, l);
    if (msg == WM_CREATE) { self->Create(); return 0; }
    if (msg == WM_SIZE) { self->Layout(); return 0; }
    if (self->environment && (msg == WM_SETTINGCHANGE || msg == WM_SYSCOLORCHANGE || msg == WM_THEMECHANGED ||
        (msg == win::kWinPresentationSettingsChanged && self->environment->AcceptsNotification(w)))) {
      self->RefreshEnvironment();
    }
    if (msg == kWindowDpiChanged) {
      auto const& frame = *reinterpret_cast<RECT const*>(l);
      SetWindowPos(hwnd, nullptr, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top,
                   SWP_NOZORDER | SWP_NOACTIVATE);
      self->RefreshEnvironment();
      return 0;
    }
    if (self->environment && (msg == WM_ERASEBKGND || msg == WM_CTLCOLORSTATIC)) {
      auto dc = reinterpret_cast<HDC>(w);
      auto brush = self->environment->background_brush();
      if (msg == WM_ERASEBKGND) {
        RECT frame{};
        GetClientRect(hwnd, &frame);
        FillRect(dc, &frame, brush);
        return 1;
      }
      SetTextColor(dc, self->environment->foreground());
      SetBkColor(dc, self->environment->background());
      return reinterpret_cast<LRESULT>(brush);
    }
    if (msg == WM_GETMINMAXINFO) {
      auto m = reinterpret_cast<MINMAXINFO*>(l);
      m->ptMinTrackSize = self->MinimumFrame();
      return 0;
    }
    if (msg == WM_APP + 1) { self->Render(); return 0; }
    if (msg == WM_COMMAND) { self->CommandMessage(w); return 0; }
    if (msg == WM_TIMER) {
      KillTimer(hwnd, w);
      if (w == 2) {
        if (!self->Lifecycle()) SendMessageW(self->slow, BM_CLICK, 0, 0);
        SendMessageW(self->languages, LB_SETCURSEL, 1, 0);
        SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(LanguageList, LBN_SELCHANGE), reinterpret_cast<LPARAM>(self->languages));
      } else PostMessageW(hwnd, WM_CLOSE, 0, 0);
      return 0;
    }
    if (msg == WM_CLOSE) {
      if (self->ui) { RECT r; GetWindowRect(hwnd, &r); self->Send({"frame", "", MulDiv(r.left,96,self->dpi), MulDiv(r.top,96,self->dpi), MulDiv(r.right-r.left,96,self->dpi), MulDiv(r.bottom-r.top,96,self->dpi)}); }
      self->language_name.Clear(self->languages);
      self->release_name.Clear(self->releases);
      self->progress_name.Clear(self->progress);
      self->note_name.Clear(self->note);
      self->clone_name.Clear(self->clones);
      self->runtime.RequestStop(); DestroyWindow(hwnd); return 0;
    }
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd, msg, w, l);
  }
};
}
int RunNative(Options const& options) {
  win::EnsureWinProcessDpiAwareness();
  INITCOMMONCONTROLSEX controls{sizeof controls, ICC_PROGRESS_CLASS}; InitCommonControlsEx(&controls);
  Window app{options};
  WNDCLASSW cls{}; cls.hInstance = GetModuleHandleW(nullptr); cls.lpszClassName = L"AppTraverseUpdateLab";
  cls.lpfnWndProc = Window::Proc; cls.hCursor = LoadCursor(nullptr, IDC_ARROW); cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
  if (!RegisterClassW(&cls)) Fail("native window class registration failed");
  HWND window = CreateWindowW(cls.lpszClassName, L"UpdateLab", WS_OVERLAPPEDWINDOW,
      160, 120, 820, 720, nullptr, nullptr, cls.hInstance, &app);
  if (!window) Fail("native window creation failed");
  app.model = std::thread{[&] { Session session{options, app.runtime}; app.result = session.Run([&](auto) { PostMessageW(window, WM_APP+1,0,0); }); }};
  ShowWindow(window, SW_SHOW); UpdateWindow(window);
  if (options.auto_close_ms) SetTimer(window, 1, options.auto_close_ms, nullptr);
  MSG message;
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    if (app.note && message.hwnd == app.note && message.message == WM_KEYDOWN && message.wParam == VK_RETURN) {
      SendMessageW(app.save, BM_CLICK, 0, 0);
      continue;
    }
    if (!IsDialogMessageW(window, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
  }
  app.runtime.RequestStop(); app.runtime.AbandonUnconsumedPublicationsForTeardown(); app.model.join();
  if (app.artwork_bitmap) DeleteObject(app.artwork_bitmap);
  if (app.localized_artwork_bitmap) DeleteObject(app.localized_artwork_bitmap);
  return app.result;
}
}
