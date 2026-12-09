// Runtime browser capability. Endpoints never enter a UI Event/publication.
(() => {
  let registration;
  const supported=()=>isSecureContext&&'serviceWorker' in navigator&&'PushManager' in window;
  const report=subscription=>{
    if(!subscription)return;
    const pointer=stringToNewUTF8(subscription.endpoint);
    try{Module._EditorRegisterWebPush(pointer);}finally{_free(pointer);}
  };
  async function restore(){
    if(!supported())return false;
    if(Notification.permission==='denied'){Module._EditorRemoveWebPush();return false;}
    registration=registration||await navigator.serviceWorker.register('./editor-push-worker.js');
    const subscription=await registration.pushManager.getSubscription();
    if(subscription)report(subscription);
    return !!subscription;
  }
  async function subscribe(publicKey){
    if(!supported())return false;
    const key=publicKey||new URLSearchParams(location.search).get('vapidPublic');
    if(!key)return false;
    // Call from a user gesture in the host surface. The browser owns permission.
    const raw=Uint8Array.from(atob(key.replace(/-/g,'+').replace(/_/g,'/')),c=>c.charCodeAt(0));
    if(raw.length!==65||raw[0]!==4)return false;
    registration=registration||await navigator.serviceWorker.register('./editor-push-worker.js');
    const subscription=await registration.pushManager.subscribe({userVisibleOnly:true,applicationServerKey:raw});
    report(subscription);return true;
  }
  async function remove(){
    if(supported()){
      registration=registration||await navigator.serviceWorker.getRegistration('./');
      const current=await registration?.pushManager.getSubscription();
      if(current&&!await current.unsubscribe())return false;
    }
    Module._EditorRemoveWebPush();return true;
  }
  window.AppTraverseEditorPush={restore,subscribe,remove};
  navigator.serviceWorker?.addEventListener('message',event=>{
    if(event.data?.type==='editor-push-registration-changed')restore().catch(()=>{});
  });
})();
