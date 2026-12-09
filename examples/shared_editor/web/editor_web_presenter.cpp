#include "editor_web_presenter.h"
#include <emscripten.h>
#include <cstdlib>
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/platform/web/web_js_handle.h"
#include "apptraverse/platform/web/web_ui_dom_em.h"
#include "apptraverse/platform/web/web_ui_push_button_presenter.h"
#include "apptraverse/platform/web/web_ui_text_control_presenter.h"
#include "apptraverse/platform/web/web_ui_window_presenter.h"
#include "apptraverse/platform/web/web_ui_list_presenter.h"
namespace apptraverse::example::shared_editor::gui {
APPTRAVERSE_REGISTER(EditorWebPresenter);
class EditorWebCredentials : public ui::UiTextControlPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeCredentialsPresenter",EditorWebCredentials,ui::UiTextControlPresenter,0)
 protected:EditorWebCredentials()=default;
 public:
  explicit EditorWebCredentials(ae::ObjProp p):UiTextControlPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  void OnLoad()override;
  void OnModelChanged()override;
  void OnUnload()override;
  void Login(){auto const& model=static_cast<EditorText const&>(*control);model_proxy->Invoke(model.owner.id(),&EditorUi::Action,model.role==kInvite?kJoin:kLogin);}
 private:emscripten::EM_VAL element_{nullptr};std::uint64_t request_{};
};
APPTRAVERSE_REGISTER(EditorWebCredentials);
class EditorWebChoice:public ui::web::WebListContainerPresenter{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeChoicePresenter",EditorWebChoice,ui::web::WebListContainerPresenter,0)
 protected:EditorWebChoice()=default;
 public:
  explicit EditorWebChoice(ae::ObjProp p):WebListContainerPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  bool EnabledForPresentation()const override{return static_cast<EditorChoice const&>(*container).shown;}
  void OnLoad()override;void OnModelChanged()override;void OnUnload()override;
 private:emscripten::EM_VAL select_{nullptr};
};
APPTRAVERSE_REGISTER(EditorWebChoice);
extern "C" {
EMSCRIPTEN_KEEPALIVE void EditorChoiceSelection(void* self,int index){if(index>=0)static_cast<EditorWebChoice*>(self)->SubmitListRowSelectionChangedFromUi(static_cast<std::size_t>(index));}
EMSCRIPTEN_KEEPALIVE void EditorCredentialsLogin(void* self){static_cast<EditorWebCredentials*>(self)->Login();}
EMSCRIPTEN_KEEPALIVE void EditorNativeEdited(void* self, char const* value) {
  static_cast<EditorWebPresenter*>(self)->Edited(value);
}
APPTRAVERSE_EM_JS_HANDLE(CreateChoice,(unsigned id,void* self),(id,self),{
  const el=document.createElement('select');el.size=3;el.dataset.apptraverseControlId=String(id);el.style.boxSizing='border-box';
  el.__choice=()=>Module._EditorChoiceSelection(self,el.selectedIndex);el.addEventListener('change',el.__choice);return Emval.toHandle(el);
});
EM_JS(void,SyncChoice,(emscripten::EM_VAL handle,emscripten::EM_VAL values,int selected,char const* label,int x,int y,int width,int height),{
  const el=Emval.toValue(Number(handle)),labels=Emval.toValue(Number(values));el.setAttribute('aria-label',UTF8ToString(Number(label)));
  if(el.options.length!==labels.length||labels.some((value,index)=>el.options[index].text!==value)){
    el.replaceChildren();for(const value of labels){const option=document.createElement('option');option.textContent=value;el.append(option);}
  }
  el.selectedIndex=selected;Object.assign(el.style,{position:'absolute',left:x+'px',top:y+'px',width:width+'px',height:height+'px'});
});
EM_JS(void,DisposeChoice,(emscripten::EM_VAL handle),{const el=Emval.toValue(Number(handle));el.removeEventListener('change',el.__choice);});
APPTRAVERSE_EM_JS_HANDLE(CreateCredentials,(unsigned id,void* self),(id,self),{
  const el=document.createElement('input');el.type='password';el.autocomplete='off';
  el.setAttribute('aria-label','Account password');el.dataset.apptraverseControlId=String(id);
  el.style.boxSizing='border-box';
  el.__key=event=>{if(event.key==='Enter'&&!event.isComposing){event.preventDefault();Module._EditorCredentialsLogin(self);}};
  el.addEventListener('keydown',el.__key);return Emval.toHandle(el);
});
EM_JS(char*,ReadCredentials,(emscripten::EM_VAL handle),{return stringToNewUTF8(Emval.toValue(Number(handle)).value);});
EM_JS(void,SyncCredentials,(emscripten::EM_VAL handle,int busy,int signedIn,int visible,char const* name,int x,int y,int width,int height),{
  const el=Emval.toValue(Number(handle));el.disabled=!!busy;el.hidden=!visible;if(signedIn)el.value='';
  el.setAttribute('aria-label',UTF8ToString(Number(name)));
  Object.assign(el.style,{position:'absolute',left:x+'px',top:y+'px',width:width+'px',height:height+'px'});
});
EM_JS(void,DisposeCredentials,(emscripten::EM_VAL handle),{const el=Emval.toValue(Number(handle));el.removeEventListener('keydown',el.__key);el.value='';});
EMSCRIPTEN_KEEPALIVE void EditorNativeSelection(void* self, double start, double end) {
  static_cast<EditorWebPresenter*>(self)->Selection(static_cast<std::uint64_t>(start), static_cast<std::uint64_t>(end));
}
EMSCRIPTEN_KEEPALIVE void EditorNativeCommand(void* self, unsigned command) {
  static_cast<EditorWebPresenter*>(self)->Command(command);
}
}
// JavaScript measures native textarea text coordinates only. Shared editing,
// undo and stable caret reconciliation remain in native model Events.
APPTRAVERSE_EM_JS_HANDLE(CreateEditor, (unsigned id, void* self), (id, self), {
  const el = document.createElement('textarea');
  el.dataset.apptraverseControlId = String(id);
  el.setAttribute('aria-label', 'Shared document');
  el.spellcheck = false;
  el.style.cssText = 'box-sizing:border-box;resize:none;font:16px/1.65 ui-monospace,monospace;padding:12px;tab-size:4;';
  el.__layer = document.createElement('div');
  el.__layer.style.cssText = 'position:absolute;pointer-events:none;overflow:hidden;z-index:2;';
  el.__layer.setAttribute('aria-hidden', 'true');
  el.__measure = document.createElement('div');
  el.__measure.style.cssText = 'position:fixed;visibility:hidden;white-space:pre-wrap;overflow-wrap:break-word;top:-100000px;left:0;';
  document.body.append(el.__measure);
  el.__peers = [];
  el.__draw = () => {
    if (!el.parentElement) return;
    const style = getComputedStyle(el), measure = el.__measure, layer = el.__layer;
    if (layer.parentElement !== el.parentElement) el.parentElement.append(layer);
    Object.assign(layer.style, {left:el.style.left,top:el.style.top,width:el.style.width,height:el.style.height});
    for (const key of ['font','letterSpacing','wordSpacing','padding','border','boxSizing','tabSize','lineHeight']) measure.style[key] = style[key];
    measure.style.width = el.clientWidth + 'px';
    measure.style.boxSizing = 'border-box';
    measure.style.border = '0';
    layer.replaceChildren();
    const text = Array.from(el.value), line = parseFloat(style.lineHeight) || 24;
    let index = 0;
    for (const peer of el.__peers) {
      measure.replaceChildren(document.createTextNode(text.slice(0, peer.end).join('')));
      const marker = document.createElement('span');
      marker.textContent = '\u200b';
      measure.append(marker, document.createTextNode(text.slice(peer.end).join('') || ' '));
      const a = marker.getBoundingClientRect(), b = measure.getBoundingClientRect();
      const x = a.left-b.left-el.scrollLeft, y = a.top-b.top-el.scrollTop;
      if (y+line < 0 || y > el.clientHeight || x < 0 || x > el.clientWidth) continue;
      let hash=0; for (const c of peer.uid) hash=(hash*33+c.charCodeAt(0))>>>0;
      const color=['#9e1957','#006870','#3e4aaa','#994700'][hash%4];
      const caret=document.createElement('span');
      caret.style.cssText=`position:absolute;left:${x}px;top:${y}px;height:${line}px;border-left:2px solid ${color};`;
      const name=document.createElement('span'); name.textContent=peer.name;
      name.style.cssText=`position:absolute;left:3px;top:${(index++%2)*line}px;color:${color};background:Canvas;font:12px/16px system-ui,sans-serif;white-space:nowrap;padding:0 2px;`;
      caret.append(name);layer.append(caret);
    }
  };
  el.__selection = () => Module._EditorNativeSelection(self, Array.from(el.value.slice(0,el.selectionStart)).length, Array.from(el.value.slice(0,el.selectionEnd)).length);
  el.__edit = () => { const ptr=stringToNewUTF8(el.value); Module._EditorNativeEdited(self,ptr); _free(ptr); el.__selection(); };
  el.__key = e => {
    if ((e.ctrlKey||e.metaKey) && (e.key.toLowerCase()==='z'||e.key.toLowerCase()==='y')) {
      e.preventDefault(); Module._EditorNativeCommand(self, e.key.toLowerCase()==='y'||e.shiftKey ? 205 : 204);
    }
  };
  el.__before = e => {
    if (e.inputType==='historyUndo'||e.inputType==='historyRedo') {
      e.preventDefault();Module._EditorNativeCommand(self,e.inputType==='historyUndo'?204:205);
    }
  };
  el.addEventListener('input',el.__edit);el.addEventListener('keydown',el.__key);el.addEventListener('beforeinput',el.__before);
  for(const event of ['select','keyup','click'])el.addEventListener(event,el.__selection);
  el.addEventListener('scroll',el.__draw);
  return Emval.toHandle(el);
});
EM_JS(void, SyncEditor, (emscripten::EM_VAL handle, char const* value, char const* name,int apply, int enabled, emscripten::EM_VAL peers, int x, int y, int width, int height), {
  const el=Emval.toValue(Number(handle)),text=UTF8ToString(Number(value));
  el.setAttribute('aria-label',UTF8ToString(Number(name)));
  if(apply && el.value!==text) {
    const a=el.selectionStart,b=el.selectionEnd,d=el.selectionDirection;
    el.value=text;
    el.setSelectionRange(Math.min(a,text.length),Math.min(b,text.length),d);
  }
  el.disabled=!enabled;
  Object.assign(el.style,{position:'absolute',left:x+'px',top:y+'px',width:width+'px',height:height+'px'});
  el.__peers=apply?Emval.toValue(Number(peers)):[];
  el.__draw();
});
EM_JS(void, DisposeEditor, (emscripten::EM_VAL handle), {
  const el=Emval.toValue(Number(handle));el.__measure.remove();el.__layer.remove();
  el.removeEventListener('input',el.__edit);el.removeEventListener('keydown',el.__key);el.removeEventListener('beforeinput',el.__before);
  for(const event of ['select','keyup','click'])el.removeEventListener(event,el.__selection);
  el.removeEventListener('scroll',el.__draw);
});
void ConfigureWebUi() {
  using namespace ui::web;
  EnsureWebUiPresenterRegistration();
  (void)&g_apptraverse_registrar_EditorWebPresenter;
  auto environment = ReadWebDeviceEnvironment();
  ConfigureFactories({
      [](ae::Domain& d) { return WebDesktopWindowPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return WebTextControlPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return EditorWebPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return WebPushButtonPresenter::ptr::Create(ae::CreateWith{d}); },
      [environment](ui::UiDeviceState& state) { state.ObserveEnvironment(environment, ui::UiEnvironmentReason::kStartup); },
      [](ae::Domain& d) { return EditorWebCredentials::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return CreateWebLogo(d); },
      [](ae::Domain& d) { return EditorWebChoice::ptr::Create(ae::CreateWith{d}); }});
}
void EditorWebCredentials::OnLoad(){
  auto* window=static_cast<ui::web::WebDesktopWindowPresenter*>(window_presenter.operator->());
  element_=CreateCredentials(control_id,this);ui::web::AppendDomChild(window->ClientMountHandle(),element_);
  window->RegisterChildControl(element_,control_id);
  request_=static_cast<EditorText const&>(*control).credential_request;OnModelChanged();
}
void EditorWebCredentials::OnModelChanged(){
  auto const& model=static_cast<EditorText const&>(*control);
  if(model.credential_request!=request_){
    request_=model.credential_request;char* native=ReadCredentials(element_);
    std::string password{native};std::free(native);
    if(model.role==kInvite)model_proxy->Invoke(model.owner.id(),&EditorUi::SubmitPrivateJoin,std::move(password));
    else model_proxy->Invoke(model.owner.id(),&EditorUi::SubmitCredentials,model.credential_mode,std::move(password));
  }
  auto frame=window_presenter->ResolveChildLayout({0,0,1,1,control_id});
  SyncCredentials(element_,model.role==kInvite?model.read_only:model.document.account_busy,
      model.role==kInvite?model.document.in_room:model.document.signed_in,model.visible,model.accessible_label.c_str(),frame.x,frame.y,frame.width,frame.height);
}
void EditorWebCredentials::OnUnload(){
  static_cast<ui::web::WebDesktopWindowPresenter*>(window_presenter.operator->())->UnregisterChildControl(element_);
  DisposeCredentials(element_);ui::web::RemoveDomNode(element_);ui::web::ReleaseOwnedEmvalHandle(element_);element_=nullptr;
}
void EditorWebChoice::OnLoad(){
  auto* window=static_cast<ui::web::WebDesktopWindowPresenter*>(window_presenter.operator->());select_=CreateChoice(control_id,this);
  ui::web::AppendDomChild(window->ClientMountHandle(),select_);window->RegisterChildControl(select_,control_id);OnModelChanged();
}
void EditorWebChoice::OnModelChanged(){
  auto values=emscripten::val::array();for(auto const& label:ResolveListRowPrimaryTexts(0))values.call<void>("push",label);
  auto const& model=static_cast<EditorChoice const&>(*container);auto frame=window_presenter->ResolveChildLayout({0,0,100,78,control_id});
  auto label=model.label->Resolve(0);SyncChoice(select_,values.as_handle(),model.selection_index,label.c_str(),frame.x,frame.y,frame.width,frame.height);
}
void EditorWebChoice::OnUnload(){
  static_cast<ui::web::WebDesktopWindowPresenter*>(window_presenter.operator->())->UnregisterChildControl(select_);
  DisposeChoice(select_);ui::web::RemoveDomNode(select_);ui::web::ReleaseOwnedEmvalHandle(select_);select_=nullptr;
}
void EditorWebPresenter::OnLoad() {
  auto* window = static_cast<ui::web::WebDesktopWindowPresenter*>(window_presenter.operator->());
  element_ = CreateEditor(control_id, this);
  ui::web::AppendDomChild(window->ClientMountHandle(), element_);
  window->RegisterChildControl(element_, control_id);
  OnModelChanged();
}
void EditorWebPresenter::OnModelChanged() {
  auto const& model = static_cast<EditorText const&>(*control);
  bool apply = model.document.edit_sequence >= edit_sequence_;
  if (apply) { shown_revision_ = model.document.revision; edit_sequence_ = model.document.edit_sequence; }
  auto peers = emscripten::val::array();
  for (auto const& caret : model.document.carets) {
    if (caret.uid == model.document.local_uid) continue;
    auto peer = emscripten::val::object();
    peer.set("name", caret.name); peer.set("uid", caret.uid); peer.set("end", static_cast<double>(caret.end));
    peers.call<void>("push", peer);
  }
  auto frame = window_presenter->ResolveChildLayout({0, 0, 1, 1, control_id});
  SyncEditor(element_, model.text.c_str(),model.accessible_label.c_str(), apply, model.enabled, peers.as_handle(), frame.x, frame.y, frame.width, frame.height);
  static_cast<ui::web::WebDesktopWindowPresenter*>(window_presenter.operator->())->RefreshLayout();
}
void EditorWebPresenter::Edited(std::string value) {
  auto const& model = static_cast<EditorText const&>(*control);
  model_proxy->Invoke(model.owner.id(), &EditorUi::ReplaceText, shown_revision_, std::move(value), ++edit_sequence_);
}
void EditorWebPresenter::Selection(std::uint64_t start, std::uint64_t end) {
  auto const& model = static_cast<EditorText const&>(*control);
  model_proxy->Invoke(model.owner.id(), &EditorUi::MoveCaret, shown_revision_, start, end);
}
void EditorWebPresenter::Command(unsigned action) {
  auto const& model = static_cast<EditorText const&>(*control);
  model_proxy->Invoke(model.owner.id(), &EditorUi::Action, action);
}
void EditorWebPresenter::OnUnload() {
  static_cast<ui::web::WebDesktopWindowPresenter*>(window_presenter.operator->())->UnregisterChildControl(element_);
  DisposeEditor(element_); ui::web::RemoveDomNode(element_); ui::web::ReleaseOwnedEmvalHandle(element_); element_ = nullptr;
}
}
