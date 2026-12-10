// Isolated bridge tests; these never claim a real Google authentication.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const source=fs.readFileSync(require('node:path').join(__dirname,'../editor-google.js'),'utf8');
function surface(){
  const calls=[],freed=[],memory=new Uint8Array(65536);let next=64,configuration;
  const node=()=>({children:[],setAttribute(){},appendChild(child){this.children.push(child);},show(){this.open=true;},close(){this.open=false;},remove(){this.removed=true;}});
  const context={console,Promise,Number,HEAPU8:memory,crossOriginIsolated:true,IdentityCredential:class{},
    document:{head:node(),body:node(),createElement:node},
    stringToNewUTF8(value){const at=next;next+=value.length+16;memory.set(Buffer.from(value),at);return at;},
    _free(pointer){freed.push(pointer);},
    Module:{_EditorGoogleComplete(request,proof,error){const read=at=>Buffer.from(memory.subarray(at,memory.indexOf(0,at))).toString();calls.push({request,proof:read(proof),error:read(error)});}},
    google:{accounts:{id:{initialize(value){configuration=value;},renderButton(){}}}}};
  context.window=context;vm.runInNewContext(source,context);
  return {context,calls,freed,memory,configuration:()=>configuration};
}
(async()=>{
  const test=surface();assert.equal(await test.context.AppTraverseEditorGoogle.start('real-owner.apps.googleusercontent.com','authority-nonce',7),true);
  assert.equal(test.configuration().nonce,'authority-nonce');assert.equal(test.configuration().use_fedcm_for_button,true);
  test.configuration().callback({credential:'isolated.unit.proof'});assert.deepEqual(test.calls,[{request:7,proof:'isolated.unit.proof',error:''}]);
  assert.equal(test.freed.length,2);assert.equal(test.memory.subarray(test.freed[0],test.freed[0]+19).some(value=>value!==0),false);
  const cancelled=surface();await cancelled.context.AppTraverseEditorGoogle.start('owner.apps.googleusercontent.com','nonce',8);cancelled.context.AppTraverseEditorGoogle.cancel();
  cancelled.configuration().callback({credential:'late.must.be.ignored'});assert.equal(cancelled.calls.length,1);assert.equal(cancelled.calls[0].error,'cancelled');
  const rejected=surface();assert.equal(await rejected.context.AppTraverseEditorGoogle.start('untrusted','nonce',9),false);assert.equal(rejected.calls[0].error,'unavailable');
  console.log('PASS isolated GIS bridge: authority nonce, typed private completion, buffer wipe, cancellation and rejected configuration');
})().catch(error=>{console.error(error);process.exitCode=1;});
