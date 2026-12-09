#include <emscripten.h>
#include <emscripten/proxying.h>
#include <emscripten/threading.h>
#include <condition_variable>
#include <mutex>
#include "apptraverse/platform/web/web_idbfs.h"
#include "apptraverse/platform/web/web_presentation_host.h"
#include "editor_ui_session.h"
#include "editor_web_presenter.h"
namespace gui = apptraverse::example::shared_editor::gui;
namespace {
auto* queue = em_proxying_queue_create();
std::unique_ptr<gui::Session> session;
apptraverse::ui::web::WebPresentationHost host;
emscripten::val mount = emscripten::val::undefined();
struct Barrier { std::mutex mutex; std::condition_variable ready; bool done{}, ok{}; };
EM_JS(void, BeginStore, (Barrier* barrier), {
  const mount = FS.lookupPath('/shared-editor', {follow_mount:true}).node.mount;
  IDBFS.syncfs(mount,false,error=>Module._EditorStored(barrier,error?0:1));
});
bool Flush() {
  Barrier barrier;
  if (!emscripten_proxy_async(queue, emscripten_main_runtime_thread_id(),
      [](void* value) { BeginStore(static_cast<Barrier*>(value)); }, &barrier)) return false;
  std::unique_lock lock(barrier.mutex);
  barrier.ready.wait(lock, [&] { return barrier.done; });
  return barrier.ok;
}
void Changed() {
  if (!emscripten_proxy_async(queue, emscripten_main_runtime_thread_id(),
      [](void*) { if (session) session->ApplyPublication(&host); }, nullptr)) std::abort();
}
EM_JS(void, StartQuery, (), {
  const query=new URLSearchParams(location.search),profile=query.get('profile')||'default';
  if(!/^[A-Za-z0-9_-]+$/.test(profile))throw Error('Invalid profile');
  const values=[query.get('name')||'Web',query.get('invite')||'',profile,query.get('accountsService')||'',query.get('mailboxService')||''].map(value=>stringToNewUTF8(value));
  Module._EditorStart(values[0],values[1],values[2],query.get('role')==='client'?0:1,values[3],values[4]);
  values.forEach(pointer=>_free(pointer));
});
}
extern "C" {
EMSCRIPTEN_KEEPALIVE void EditorStored(Barrier* barrier, int ok) {
  std::lock_guard lock(barrier->mutex);barrier->ok=ok;barrier->done=true;barrier->ready.notify_one();
}
EMSCRIPTEN_KEEPALIVE void EditorStart(char const* who, char const* invited,
                                    char const* profile, int is_host,char const* accounts,char const* mailbox) {
  std::string name{who},invite{invited},key{profile},authority{accounts},store{mailbox};
  apptraverse::web::MountIdbfsAndSyncLoad("/shared-editor", [name,invite,key,is_host,authority,store] {
    gui::EnsureUiRegistration();gui::ConfigureWebUi();
    mount=emscripten::val::global("document").call<emscripten::val>("getElementById",std::string{"editor"});
    host.mount=mount.as_handle();
    session=std::make_unique<gui::Session>("/shared-editor/"+key,name,is_host!=0,invite,Changed,
        apptraverse::example::shared_editor::EditorSession::PrepareProfile{},Flush);
    if(!authority.empty())session->ConfigureAccounts(authority);
    if(!store.empty())session->ConfigureMailbox(store);
    session->Start();
    emscripten_run_script("document.getElementById('loading').hidden=true");
  }, [] { emscripten_run_script("document.getElementById('loading').textContent='Could not load editor profile'"); });
}
EMSCRIPTEN_KEEPALIVE void EditorBoot() { StartQuery(); }
}
int main() { return 0; }
