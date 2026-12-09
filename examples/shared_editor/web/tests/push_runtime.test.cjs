const assert=require('node:assert/strict');
const fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
(async()=>{
  let endpoint='https://fcm.googleapis.com/fcm/send/device-one',registered=[],removed=0,subscribed=0;
  const listeners={};
  const subscription=()=>({endpoint,unsubscribe:async()=>true});
  const registration={pushManager:{getSubscription:async()=>subscription(),subscribe:async options=>{assert.equal(options.userVisibleOnly,true);subscribed++;return subscription();}}};
  const context={window:{PushManager:{}},isSecureContext:true,Notification:{permission:'granted'},
    navigator:{serviceWorker:{register:async()=>registration,getRegistration:async()=>registration,addEventListener:(name,fn)=>listeners[name]=fn}},
    Module:{_EditorRegisterWebPush:pointer=>registered.push(pointer),_EditorRemoveWebPush:()=>removed++},
    stringToNewUTF8:value=>value,_free:()=>{},location:{search:'?invite=PRIVATE_INVITE'},URLSearchParams,
    Uint8Array,atob:value=>Buffer.from(value,'base64').toString('binary')};
  vm.runInNewContext(fs.readFileSync(path.join(__dirname,'../editor-push.js'),'utf8'),context);
  const api=context.window.AppTraverseEditorPush;
  assert.equal(await api.restore(),true);assert.deepEqual(registered,[endpoint]);
  endpoint='https://fcm.googleapis.com/fcm/send/device-two';
  listeners.message({data:{type:'editor-push-registration-changed'}});await new Promise(resolve=>setImmediate(resolve));
  assert.equal(registered.at(-1),endpoint);
  const key=Buffer.concat([Buffer.from([4]),Buffer.alloc(64,1)]).toString('base64url');
  assert.equal(await api.subscribe(key),true);assert.equal(subscribed,1);
  context.Notification.permission='denied';assert.equal(await api.restore(),false);assert.equal(removed,1);
  assert.equal(await api.remove(),true);assert.equal(removed,2);

  let visible=true,shown=[],notified=0,focused=0,promise;
  const workerListeners={};
  const worker={self:{location:{href:'https://example.test/editor/editor-push-worker.js?invite=SECRET'},addEventListener:(kind,fn)=>workerListeners[kind]=fn,
    registration:{showNotification:async(title,options)=>shown.push({title,options})}},URL,
    clients:{matchAll:async()=>[{visibilityState:visible?'visible':'hidden',postMessage:message=>{assert.equal(message.type,'editor-push-registration-changed');notified++;},focus:async()=>focused++}],
      openWindow:async()=>assert.fail('existing window should focus')}};
  vm.runInNewContext(fs.readFileSync(path.join(__dirname,'../editor-push-worker.js'),'utf8'),worker);
  const run=async(kind,extra={})=>{workerListeners[kind]({...extra,waitUntil:p=>promise=p});await promise;};
  await run('push');assert.equal(shown.length,0);
  visible=false;await run('push');assert.equal(shown.length,1);
  assert.equal(shown[0].options.data.url,'https://example.test/editor/');
  assert.equal(JSON.stringify(shown).includes('SECRET'),false);
  await run('pushsubscriptionchange');assert.equal(notified,1);
  await run('notificationclick',{notification:{close(){}}});assert.equal(focused,1);
  console.log('PASS editor Web runtime subscription rotation/removal, permission denial and payload-free worker');
})().catch(error=>{console.error(error);process.exitCode=1;});
