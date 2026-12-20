#include <emscripten.h>
#include <emscripten/proxying.h>
#include <emscripten/threading.h>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <optional>
#ifdef APPTRAVERSE_CHAT_WEB_LOCAL_FIXTURE
#include <algorithm>
#include "chat_memory_transport.h"
#endif
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/web/web_idbfs.h"
#include "apptraverse/platform/web/web_presentation_host.h"
#include "apptraverse/platform/web/web_ui_list_presenter.h"
#include "apptraverse/platform/web/web_ui_push_button_presenter.h"
#include "apptraverse/platform/web/web_ui_text_control_presenter.h"
#include "apptraverse/platform/web/web_ui_window_presenter.h"
#include "chat_ui_session.h"
namespace gui = apptraverse::chat::gui;
namespace {
constexpr char kUiStorageMount[] = "/shared-chat-ui-s0";
#ifdef APPTRAVERSE_CHAT_WEB_LOCAL_FIXTURE
namespace chat = apptraverse::chat;
constexpr char kFixtureGuiUid[] = "00000000-0000-4000-8000-000000000001";
constexpr char kFixturePeerUid[] = "00000000-0000-4000-8000-000000000002";
struct LocalPeerFixture {
  explicit LocalPeerFixture(std::filesystem::path path, bool gui_host)
      : gui_host{gui_host},
        remote{std::move(path), "Local fixture peer", {}, {}, {},
               chat::test::Adapters(hub, kFixturePeerUid)} {}

  chat::test::Hub hub;
  bool gui_host;
  chat::ChatSession remote;
};
std::unique_ptr<LocalPeerFixture> fixture;
#endif
std::unique_ptr<gui::Session> session;
auto* queue = em_proxying_queue_create();
struct Barrier {
  std::mutex mutex;
  std::condition_variable ready;
  bool done{}, ok{};
};
// clang-format off
EM_JS(void, BeginTransportStore, (Barrier * barrier), {
  var mount =
      FS.lookupPath('/shared-network', {follow_mount : true}).node.mount;
  IDBFS.syncfs(
      mount, false,
      function(error) { Module._SharedStored(barrier, error ? 0 : 1); });
});
bool FlushTransport() {
  Barrier barrier;
  if (!emscripten_proxy_async(
          queue, emscripten_main_runtime_thread_id(),
          [](void* value) {
            BeginTransportStore(static_cast<Barrier*>(value));
          },
          &barrier))
    return false;
  std::unique_lock lock(barrier.mutex);
  barrier.ready.wait(lock, [&] { return barrier.done; });
  return barrier.ok;
}
apptraverse::ui::web::WebPresentationHost host{.coalesce_native_text_edits = true};
emscripten::val mount = emscripten::val::undefined();
std::uint64_t copied{};
std::vector<std::string> presented_message_ids;
apptraverse::ui::UiLanguage BrowserLanguage() {
  auto const language = emscripten::val::global("navigator")["language"]
                            .as<std::string>();
  return language.substr(0, language.find('-')) == "ru"
             ? apptraverse::ui::UiLanguage::kRussian
             : apptraverse::ui::UiLanguage::kEnglish;
}
EM_JS(void, SetShellLanguage, (int russian), {
  const language = russian ? 'ru' : 'en';
  if (document.documentElement.lang === language) return;
  document.documentElement.lang = language;
  document.title = russian ? 'Чат SharedNode' : 'SharedNode Chat';
  document.getElementById('loading').textContent = russian ? 'Загрузка…' : 'Loading…';
  document.getElementById('enable-push').textContent =
      russian ? 'Включить уведомления' : 'Enable notifications';
});
EM_JS(void, CopyUid, (char const* uid), {
  if (!navigator.clipboard) {
    Module._SharedCopyResult(0);
    return;
  }
  navigator.clipboard.writeText(UTF8ToString(Number(uid)))
      .then(() => Module._SharedCopyResult(1),
            () => Module._SharedCopyResult(0));
});
EM_JS(void, BindChatAccessibility, (), {
  const find = id => document.querySelector('#chat [data-apptraverse-control-id="' + id + '"]');
  const label = find(111), participants = find(105), status = find(109);
  if (!label || !participants || !status)
    throw new Error('SharedNode Chat presentation is missing required controls');
  label.id = 'shared-chat-participants-label';
  participants.setAttribute('aria-labelledby', label.id);
  participants.tabIndex = 0;
  status.setAttribute('role', 'status');
});
EM_JS(int, BindTranscriptScroll, (), {
  const chat = document.getElementById('chat');
  const input = chat.querySelector('textarea[data-apptraverse-control-id="106"]');
  const previous = chat.__transcriptScroll;
  if (previous && previous.input === input) return 0;
  if (!input) throw new Error('SharedNode Chat transcript must be a textarea');
  if (previous) previous.disconnect();

  // Textarea exposes its scrollTop but offers no range geometry for its value.
  // Measure offsets in one hidden text node with the same wrapping and width.
  const mirror = document.createElement('div');
  mirror.setAttribute('aria-hidden', 'true');
  Object.assign(mirror.style, {
    position: 'fixed', top: '0', left: '-10000px', visibility: 'hidden',
    boxSizing: 'border-box', pointerEvents: 'none'
  });
  const text = document.createTextNode("");
  mirror.append(text);
  document.body.append(mirror);
  const range = document.createRange();
  const encode = new TextEncoder();
  const decode = new TextDecoder('utf-8', {ignoreBOM: true});
  const firstTrue = (count, predicate) => {
    let lo = 0;
    let hi = count;
    while (lo < hi) {
      const mid = Math.floor((lo + hi) / 2);
      if (predicate(mid)) hi = mid;
      else lo = mid + 1;
    }
    return lo;
  };
  const lineTop = offset => {
    range.setStart(text, offset);
    range.setEnd(text, offset + 1);
    return range.getBoundingClientRect().top;
  };
  const measure = () => {
    const style = getComputedStyle(input);
    mirror.style.width = input.clientWidth + 'px';
    for (const property of [
      'font', 'lineHeight', 'letterSpacing', 'wordSpacing', 'whiteSpace',
      'overflowWrap', 'wordBreak', 'tabSize', 'textIndent', 'direction',
      'paddingLeft', 'paddingRight'
    ]) mirror.style[property] = style[property];
    return lineTop(0);
  };
  let rows = [];
  let starts = [];
  let follow = true;
  let row = -1;
  let offset = 0;
  let knownTop = input.scrollTop;
  let knownWidth = input.clientWidth;
  let knownHeight = input.clientHeight;
  const apply = () => {
    if (follow) {
      input.scrollTop = input.scrollHeight;
    } else if (row >= 0 && row < rows.length && input.clientWidth > 0) {
      const origin = measure();
      const bytes = encode.encode(rows[row]);
      const column = decode.decode(bytes.subarray(0, offset)).length;
      input.scrollTop = lineTop(starts[row] + column) - origin;
    }
    knownTop = input.scrollTop;
    knownWidth = input.clientWidth;
    knownHeight = input.clientHeight;
  };
  const capture = () => {
    if (input.clientWidth !== knownWidth || input.clientHeight !== knownHeight) {
      apply();
      return;
    }
    const top = input.scrollTop;
    if (top === knownTop || !rows.length || !input.clientWidth) return;
    knownTop = top;
    if (top >= input.scrollHeight - input.clientHeight - 1) {
      Module._SharedTranscriptScrolled(-1, 0);
      return;
    }
    const origin = measure(), count = text.length - 1;
    const end = firstTrue(count, i => lineTop(i) > origin + top + 0.5);
    const visibleTop = lineTop(Math.max(0, end - 1));
    let first = firstTrue(end, i => lineTop(i) >= visibleTop);
    const visibleRow = Math.max(0, firstTrue(starts.length, i => starts[i] > first) - 1);
    const start = starts[visibleRow];
    const unit = text.data.charCodeAt(first);
    if (first > start && unit >= 0xDC00 && unit <= 0xDFFF) --first;
    Module._SharedTranscriptScrolled(visibleRow, encode.encode(text.data.slice(start, first)).length);
  };
  const resize = new ResizeObserver(apply);
  resize.observe(input);
  input.addEventListener('scroll', capture);
  chat.__transcriptScroll = {
    input, capture,
    sync(newRows, newFollow, newRow, newOffset) {
      if (!newRows && follow === newFollow && row === newRow && offset === newOffset) return;
      if (newRows) {
        rows = newRows;
        let next = 0;
        starts = rows.map(value => {
          const start = next;
          next += value.length + 1;
          return start;
        });
        text.data = rows.join('\n') + '\u200B';
      }
      follow = newFollow;
      row = newRow;
      offset = newOffset;
      apply();
    },
    disconnect() {
      resize.disconnect();
      input.removeEventListener('scroll', capture);
      mirror.remove();
    }
  };
  return 1;
});
EM_JS(void, ApplyTranscriptScroll, (emscripten::EM_VAL rows, int follow, int row, unsigned offset), {
  document.getElementById('chat').__transcriptScroll.sync(
      Emval.toValue(Number(rows)), Boolean(follow), row, offset);
});
EM_JS(void, CaptureTranscriptScroll, (), {
  const scroll = document.getElementById('chat').__transcriptScroll;
  if (scroll) scroll.capture();
});
void SyncTranscriptScroll(gui::ChatUi const& model, bool new_control) {
  auto rows = emscripten::val::undefined();
  if (new_control || presented_message_ids != model.message_ids) {
    rows = emscripten::val::array();
    for (auto const& message : model.connection.messages) {
      rows.call<void>("push", message);
    }
    presented_message_ids = model.message_ids;
  }
  auto const anchor = model.TranscriptScroll();
  auto const position = model.ResolveTranscriptScroll();
  ApplyTranscriptScroll(rows.as_handle(), anchor.message_id.empty(),
                        position ? static_cast<int>(position->row) : -1,
                        position ? position->text_byte_offset : 0);
}
void Render() {
  if (session) {
    bool const published = session->ApplyPublication(&host);
    if (auto* model = session->Mirror()) {
      bool const new_control = BindTranscriptScroll();
      if (new_control) BindChatAccessibility();
      if (published || new_control) {
        SetShellLanguage(model->presenter->locale->language_index() ==
                         static_cast<int>(apptraverse::ui::UiLanguage::kRussian));
        SyncTranscriptScroll(*model, new_control);
      }
      if (model->copy_request != copied) {
        copied = model->copy_request;
        CopyUid(model->connection.uid.c_str());
      }
    }
  }
}
void Changed() {
  if (!emscripten_proxy_async(
          queue, emscripten_main_runtime_thread_id(), [](void*) { Render(); },
          nullptr))
    std::abort();
}
EM_JS(void, ShowChatLoadError, (), {
  document.getElementById('loading').textContent =
      document.documentElement.lang === 'ru' ? 'Не удалось загрузить сохранённое состояние'
                                             : 'Could not load saved state';
});
EM_JS(void, InstallLifecycle, (), {
  const save = () => Module._SharedSave();
  addEventListener('pagehide', save);
  document.addEventListener(
      'visibilitychange', () => {
        if (document.hidden) save();
      });
});
EM_JS(void, EnableWebPush, (), {
  if (window.setupWebPush) window.setupWebPush();
});
}  // namespace
extern "C" {
EMSCRIPTEN_KEEPALIVE void SharedStored(Barrier* barrier, int ok) {
  std::lock_guard lock(barrier->mutex);
  barrier->ok = ok;
  barrier->done = true;
  barrier->ready.notify_one();
}
EMSCRIPTEN_KEEPALIVE void SharedCopyResult(int ok) {
  if (session)
    session->Proxy().Invoke(gui::RootId(), &gui::ChatUi::ClipboardResult,
                            ok != 0);
}
EMSCRIPTEN_KEEPALIVE void SharedTranscriptScrolled(int row, unsigned byte_offset) {
  if (!session || !session->Mirror()) return;
  gui::TranscriptAnchor anchor{};
  auto const& ids = session->Mirror()->message_ids;
  if (row >= 0) {
    auto const index = static_cast<std::size_t>(row);
    if (index >= ids.size()) return;
    anchor.message_id = ids[index];
    anchor.text_byte_offset = byte_offset;
  }
  session->Proxy().Invoke(gui::RootId(), &gui::ChatUi::ObserveTranscriptScroll,
                          std::move(anchor));
}
EMSCRIPTEN_KEEPALIVE void SharedRegisterWebPush(const char* endpoint) {
  if (session) session->RegisterWebPush(endpoint);
}
EMSCRIPTEN_KEEPALIVE int SharedSave() {
  if (!session || !session->Mirror()) return 1;
  CaptureTranscriptScroll();
  apptraverse::web::WebPersistentFileSnapshot local, user;
  std::filesystem::path local_file, user_file;
  if (!session->CaptureLocal(local.bytes, &local_file)) {
    apptraverse::WriteFatalStderr(
        "Could not capture the SharedNode Chat LOCAL profile checkpoint\n");
    return 0;
  }
  if (!session->CaptureUser(user.bytes, &user_file)) {
    apptraverse::WriteFatalStderr(
        "Could not capture the SharedNode Chat USER profile checkpoint\n");
    return 0;
  }
  local.path = local_file.generic_string();
  std::vector<apptraverse::web::WebPersistentFileSnapshot> files;
  files.push_back(std::move(local));
  if (!user_file.empty()) {
    user.path = user_file.generic_string();
    files.push_back(std::move(user));
  }
  if (!apptraverse::web::CommitIdbfsFilesForPageLifecycle(kUiStorageMount, files)) {
    apptraverse::WriteFatalStderr("Could not queue the SharedNode Chat profile checkpoint\n");
    return 0;
  }
  return 1;
}
#ifdef APPTRAVERSE_CHAT_WEB_LOCAL_FIXTURE
EMSCRIPTEN_KEEPALIVE void SharedFixturePreferRussian() {
  using apptraverse::ui::UiLanguage;
  session->Proxy().Invoke(session->Mirror()->profile_state.preferences.id(),
                          &gui::ChatPreferences::SetLanguage,
                          std::optional<UiLanguage>{UiLanguage::kRussian});
}
EMSCRIPTEN_KEEPALIVE int SharedFixtureTranscriptOffset() {
  auto const position = session->Mirror()->ResolveTranscriptScroll();
  return position ? static_cast<int>(position->text_byte_offset) : -1;
}
EMSCRIPTEN_KEEPALIVE void SharedFixtureRemount() {
  session->RemountPresentation();
  Render();
}
EMSCRIPTEN_KEEPALIVE int SharedFixturePreparePeer() {
  if (!fixture || !fixture->remote.View().ready) return 0;
  if (fixture->gui_host)
    fixture->remote.JoinRoom(kFixtureGuiUid);
  else
    fixture->remote.CreateRoom();
  return 1;
}
EMSCRIPTEN_KEEPALIVE void SharedFixturePeerSend(char const* text) {
  fixture->remote.Send(text);
}
EMSCRIPTEN_KEEPALIVE int SharedFixturePeerReceived(char const* text) {
  auto const view = fixture->remote.View();
  return std::any_of(view.message_records.begin(), view.message_records.end(),
                     [text](auto const& message) { return message.text == text; });
}
EMSCRIPTEN_KEEPALIVE void SharedFixtureSetDark() {
  session->Proxy().Invoke(session->Mirror()->device_state.id(),
                          &apptraverse::ui::UiDeviceState::SetAppearance,
                          apptraverse::ui::UiAppearancePreferences{
                              apptraverse::ui::UiThemeMode::kDark, false});
}
#endif
EMSCRIPTEN_KEEPALIVE void SharedStart(const char* who, const char* invited,
                                      const char* profile_name, int is_host,
                                      int load_only, const char* push_service) {
  auto name = std::string{who}, invite = std::string{invited},
       key = std::string{profile_name}, push = std::string{push_service};
  auto const language = BrowserLanguage();
  SetShellLanguage(language == apptraverse::ui::UiLanguage::kRussian);
  apptraverse::web::MountIdbfsAndSyncLoad(
      kUiStorageMount,
      [name, invite, key, is_host, load_only, push, language] {
        apptraverse::web::MountIdbfsAndSyncLoad(
            "/shared-network",
            [name, invite, key, is_host, load_only, push, language] {
              using namespace apptraverse::ui::web;
              auto const profile = std::filesystem::path{kUiStorageMount} / key;
              EnsureWebUiPresenterRegistration();
              gui::EnsureUiRegistration();
              auto environment = ReadWebDeviceEnvironment();
              gui::ConfigureUiFactories(
                  {[](ae::Domain& d) {
                     return WebDesktopWindowPresenter::ptr::Create(
                         ae::CreateWith{d});
                   },
                   [](ae::Domain& d) {
                     return WebPushButtonPresenter::ptr::Create(
                         ae::CreateWith{d});
                   },
                   [](ae::Domain& d) {
                     return WebTextControlPresenter::ptr::Create(
                         ae::CreateWith{d});
                   },
                   [](ae::Domain& d) {
                     return WebListContainerPresenter::ptr::Create(
                         ae::CreateWith{d});
                   },
                   [environment](apptraverse::ui::UiDeviceState& state) {
                     state.ObserveEnvironment(
                         environment,
                         apptraverse::ui::UiEnvironmentReason::kStartup);
                   },
                   language});
              mount = emscripten::val::global("document")
                          .call<emscripten::val>("getElementById",
                                                 std::string{"chat"});
              host.mount = mount.as_handle();
#ifdef APPTRAVERSE_CHAT_WEB_LOCAL_FIXTURE
              fixture = std::make_unique<LocalPeerFixture>(
                  std::filesystem::path{"/shared-network"} / key / "peer",
                  is_host != 0);
              session = std::make_unique<gui::Session>(
                  profile, name, is_host, invite, Changed, load_only, nullptr,
                  "/shared-network/" + key,
                  chat::test::Adapters(fixture->hub, kFixtureGuiUid));
              fixture->remote.Start();
#else
              session = std::make_unique<gui::Session>(
                  profile, name, is_host, invite, Changed, load_only,
                  FlushTransport, "/shared-network/" + key);
              if (!push.empty()) session->ConfigurePush(push);
#endif
              session->Start();
              InstallLifecycle();
#ifndef APPTRAVERSE_CHAT_WEB_LOCAL_FIXTURE
              EnableWebPush();
#endif
              emscripten_run_script(
                  "document.getElementById('loading').style.display='none'");
            },
            ShowChatLoadError);
      },
      ShowChatLoadError);
}
EM_JS(void, BeginQuery, (), {
  var query = new URLSearchParams(location.search),
      profile = query.get('profile') || 'default';
  if (!/^[A-Za-z0-9_-]+$/.test(profile))
    throw new Error('Invalid profile');
  var args =
      [
        query.get('name') || 'Web', query.get('invite') || "", profile,
        query.get('pushService') || ""
      ]
          .map(value => stringToNewUTF8(value));
  Module._SharedStart(args[0], args[1], args[2],
                      query.get('role') === 'client' ? 0 : 1,
                      query.get('loadOnly') === '1' ? 1 : 0, args[3]);
  args.forEach(ptr => _free(ptr));
});
EMSCRIPTEN_KEEPALIVE void SharedBoot() { BeginQuery(); }
}
int main() { return 0; }

// clang-format on
