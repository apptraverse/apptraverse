self.addEventListener('push',event=>{
  event.waitUntil((async()=>{
    const windows=await clients.matchAll({type:'window',includeUncontrolled:true});
    if(windows.some(window=>window.visibilityState==='visible'))return;
    // No document contents, account, invitation, address or provider credentials.
    const url=new URL('./',self.location.href).href;
    await self.registration.showNotification('AppTraverse',{body:'New update',tag:'editor-update',data:{url}});
  })());
});
self.addEventListener('notificationclick',event=>{
  event.notification.close();
  event.waitUntil((async()=>{
    const url=new URL('./',self.location.href).href;
    const windows=await clients.matchAll({type:'window',includeUncontrolled:true});
    if(windows.length){await windows[0].focus();return;}
    await clients.openWindow(url);
  })());
});
self.addEventListener('pushsubscriptionchange',event=>{
  event.waitUntil((async()=>{
    const windows=await clients.matchAll({type:'window',includeUncontrolled:true});
    for(const window of windows)window.postMessage({type:'editor-push-registration-changed'});
    // With no open app, the browser retains subscription state; next cold open
    // restores it and performs actual account-authorized native registration.
  })());
});
