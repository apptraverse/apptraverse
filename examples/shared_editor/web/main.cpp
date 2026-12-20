#include <emscripten.h>
#include <emscripten/proxying.h>
#include <emscripten/threading.h>
#include <condition_variable>
#include <mutex>
#include <fstream>
#include <iterator>
#include <map>
#include <algorithm>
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
std::string profile_root;
std::uint64_t copied{};
using GoogleCompletion=apptraverse::example::shared_editor::GoogleInteractiveCompletion;
std::map<std::uint32_t,GoogleCompletion> google_callbacks;
std::uint32_t google_request{};
EM_JS(void, BeginGoogle, (char const* client,char const* nonce,std::uint32_t request), {
  window.AppTraverseEditorGoogle.start(UTF8ToString(client),UTF8ToString(nonce),request)
    .catch(()=>Module._EditorGoogleComplete(request,0,0));
});
struct GoogleRequest{std::string client,nonce;GoogleCompletion complete;};
void StartGoogleInteractive(std::string client,std::string nonce,GoogleCompletion complete){
  auto request=std::make_unique<GoogleRequest>(GoogleRequest{std::move(client),std::move(nonce),std::move(complete)});
  if(emscripten_proxy_async(queue,emscripten_main_runtime_thread_id(),[](void* value){
    std::unique_ptr<GoogleRequest> request{static_cast<GoogleRequest*>(value)};
    auto id=++google_request;if(!id)id=++google_request;google_callbacks[id]=std::move(request->complete);
    BeginGoogle(request->client.c_str(),request->nonce.c_str(),id);
  },request.get()))request.release();
  else request->complete({{},"Google browser sign-in could not start"});
}
void CancelGoogleInteractive(){
  (void)emscripten_proxy_async(queue,emscripten_main_runtime_thread_id(),[](void*){
    emscripten_run_script("window.AppTraverseEditorGoogle.cancel()");
  },nullptr);
}
struct Barrier { std::mutex mutex; std::condition_variable ready; bool done{}, ok{}; };
EM_JS(void, BeginStore, (Barrier* barrier), {
  Module.__editorStoreQueue=Module.__editorStoreQueue||[];Module.__editorStoreQueue.push(barrier);
  if(!Module.__editorDrainStores)Module.__editorDrainStores=()=>{
    if(Module.__editorStoreBusy||!Module.__editorStoreQueue.length)return;
    Module.__editorStoreBusy=true;const next=Module.__editorStoreQueue.shift();
    const done=error=>{Module._EditorStored(next,error?0:1);Module.__editorStoreBusy=false;Module.__editorDrainStores();};
    try{const mount=FS.lookupPath('/shared-editor',{follow_mount:true}).node.mount;IDBFS.syncfs(mount,false,done);}catch(error){done(error);}
  };
  Module.__editorDrainStores();
});
bool Flush() {
  Barrier barrier;
  if (!emscripten_proxy_async(queue, emscripten_main_runtime_thread_id(),
      [](void* value) { BeginStore(static_cast<Barrier*>(value)); }, &barrier)) return false;
  std::unique_lock lock(barrier.mutex);
  barrier.ready.wait(lock, [&] { return barrier.done; });
  return barrier.ok;
}
EM_JS(void,CopyPrivateInvitation,(char const* value),{
  navigator.clipboard.writeText(UTF8ToString(Number(value))).then(()=>Module._EditorCopyResult(1),()=>Module._EditorCopyResult(0));
});
void Changed() {
  if (!emscripten_proxy_async(queue, emscripten_main_runtime_thread_id(),
      [](void*) { if (session&&session->ApplyPublication(&host)){
        auto* root=session->Mirror();if(root->copy_request!=copied){copied=root->copy_request;auto value=session->PrivateInvitation();
          if(value.empty())session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::ClipboardResult,false);else CopyPrivateInvitation(value.c_str());}
      } }, nullptr)) std::abort();
}
EM_JS(void, InstallLifecycle, (), {
  const checkpoint=()=>Module._EditorPageCheckpoint();
  addEventListener('pagehide',checkpoint);
  document.addEventListener('visibilitychange',()=>{if(document.hidden)checkpoint();});
});
EM_JS(void, CheckpointStatus,(int ok),{document.body.dataset.editorCheckpoint=ok?'ready':'failed';});
EM_JS(void, StartQuery, (), {
  const query=new URLSearchParams(location.search),profile=query.get('profile')||'default';
  if(!/^[A-Za-z0-9_-]+$/.test(profile))throw Error('Invalid profile');
  const values=[query.get('name')||'Web',query.get('invite')||'',profile,query.get('accountsService')||'',query.get('mailboxService')||'',query.get('updateProvider')||'',query.get('updateStore')||''].map(value=>stringToNewUTF8(value));
  Module._EditorStart(values[0],values[1],values[2],query.get('role')==='client'?0:1,values[3],values[4],values[5],values[6],query.get('offlineAudit')==='1'?1:0);
  values.forEach(pointer=>_free(pointer));
});
}
extern "C" {
EMSCRIPTEN_KEEPALIVE void EditorRegisterWebPush(char const* endpoint){if(session&&endpoint)session->UpdatePushToken("web",endpoint);}
EMSCRIPTEN_KEEPALIVE void EditorRemoveWebPush(){if(session)session->RemovePushToken();}
EMSCRIPTEN_KEEPALIVE void EditorCopyResult(int ok){if(session)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::ClipboardResult,ok!=0);}
EMSCRIPTEN_KEEPALIVE int EditorPageCheckpoint(){
  if(!session||!session->Mirror())return 1;
  std::vector<std::uint8_t> local;std::filesystem::path local_file;
  if(!session->CaptureLocal(local,&local_file))return 0;
  std::vector<apptraverse::web::WebPersistentFileSnapshot> files;
  std::error_code error;
  for(std::filesystem::recursive_directory_iterator it{profile_root,error},end;!error&&it!=end;it.increment(error)){
    auto const& file=it->path();auto name=file.filename().generic_string();
    if(!it->is_regular_file(error)||file==local_file||name.ends_with(".lock")||name.find(".tmp")!=std::string::npos)continue;
    std::ifstream stream{file,std::ios::binary};if(!stream)continue;
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>{stream},std::istreambuf_iterator<char>{}};
    files.push_back({file.generic_string(),std::move(bytes)});
  }
  files.push_back({local_file.generic_string(),std::move(local)});
  bool requested=apptraverse::web::CommitIdbfsFilesForPageLifecycle("/shared-editor",files);
  // Do not wait on the browser main thread: a worker checkpoint's IDBFS flush
  // itself needs this thread to report asynchronous IndexedDB completion.
  session->Checkpoint([](bool ok){
    (void)emscripten_proxy_async(queue,emscripten_main_runtime_thread_id(),[](void* value){CheckpointStatus(value!=nullptr);},ok?reinterpret_cast<void*>(1):nullptr);
  });
  return requested?1:0;
}
EMSCRIPTEN_KEEPALIVE void EditorStored(Barrier* barrier, int ok) {
  std::lock_guard lock(barrier->mutex);barrier->ok=ok;barrier->done=true;barrier->ready.notify_one();
}
EMSCRIPTEN_KEEPALIVE void EditorGoogleComplete(std::uint32_t request,char const* proof,char const* error){
  auto found=google_callbacks.find(request);if(found==google_callbacks.end())return;
  auto complete=std::move(found->second);google_callbacks.erase(found);
  std::string token=proof?proof:"";std::string reason=error?error:"";
  if(token.size()>16384){std::fill(token.begin(),token.end(),'\0');token.clear();}
  if(token.empty())reason=reason=="cancelled"?"Google sign-in cancelled":"Google sign-in unavailable in this browser";
  else reason.clear();
  complete({std::move(token),std::move(reason)});
}
EMSCRIPTEN_KEEPALIVE void EditorStart(char const* who, char const* invited,
                                    char const* profile, int is_host,char const* accounts,char const* mailbox,char const* update_provider,char const* update_store,int offline_audit) {
  std::string name{who},invite{invited},key{profile},authority{accounts},store{mailbox},provider{update_provider},components{update_store};
  apptraverse::web::MountIdbfsAndSyncLoad("/shared-editor", [name,invite,key,is_host,authority,store,provider,components,offline_audit] {
    gui::EnsureUiRegistration();gui::ConfigureWebUi();
    mount=emscripten::val::global("document").call<emscripten::val>("getElementById",std::string{"editor"});
    host.mount=mount.as_handle();
    profile_root="/shared-editor/"+key;
    session=std::make_unique<gui::Session>(profile_root,name,is_host!=0,invite,Changed,
        apptraverse::example::shared_editor::EditorSession::PrepareProfile{},Flush);
    if (offline_audit) {
      session->EnableOfflineAudit();
    } else {
      apptraverse::example::shared_editor::GoogleBrowserOptions google;google.type="web";
      google.interactive=StartGoogleInteractive;google.cancel_interactive=CancelGoogleInteractive;session->ConfigureGoogle(std::move(google));
      if(!authority.empty())session->ConfigureAccounts(authority);
      if(!store.empty())session->ConfigureMailbox(store);
      if(!provider.empty()||!components.empty()){
        apptraverse::example::shared_editor::EditorUpdateOptions options{"/shared-editor/"+key,{},components,provider,0};
        options.flush_profile=Flush;session->ConfigureUpdates(std::move(options));
      }
    }
    session->Start();
    if (!offline_audit) emscripten_run_script("window.AppTraverseEditorPush.restore().catch(()=>{})");
    InstallLifecycle();
    emscripten_run_script("document.getElementById('loading').hidden=true");
  }, [] { emscripten_run_script("document.getElementById('loading').textContent='Could not load editor profile'"); });
}
EMSCRIPTEN_KEEPALIVE void EditorBoot() { StartQuery(); }
}
int main() { return 0; }
