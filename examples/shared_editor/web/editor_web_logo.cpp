#include "editor_web_presenter.h"
#include <emscripten.h>
#include "apptraverse/platform/web/web_js_handle.h"
#include "apptraverse/platform/web/web_ui_dom_em.h"
#include "apptraverse/platform/web/web_ui_window_presenter.h"
namespace apptraverse::example::shared_editor::gui {
class EditorWebLogo:public EditorLogoPresenter{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeLogoPresenter",EditorWebLogo,EditorLogoPresenter,0)
 protected:EditorWebLogo()=default;
 public:
  explicit EditorWebLogo(ae::ObjProp p):EditorLogoPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  void OnLoad()override;void OnModelChanged()override;void OnUnload()override;
 private:emscripten::EM_VAL element_{nullptr};ae::ObjId image_;unsigned revision_{~0U};
};
APPTRAVERSE_REGISTER(EditorWebLogo);
EditorLogoPresenter::ptr CreateWebLogo(ae::Domain& domain){return EditorWebLogo::ptr::Create(ae::CreateWith{domain});}
APPTRAVERSE_EM_JS_HANDLE(CreateLogo,(unsigned id),(id),{
  const el=document.createElement('img');el.alt='Shared editor logo';el.dataset.apptraverseControlId=String(id);
  el.style.cssText='position:absolute;object-fit:contain;width:64px;height:64px;';return Emval.toHandle(el);
});
EM_JS(void,SetLogo,(emscripten::EM_VAL handle,std::uint8_t const* data,unsigned count),{
  const el=Emval.toValue(Number(handle)),previous=el.__url;
  el.__url=URL.createObjectURL(new Blob([HEAPU8.slice(Number(data),Number(data)+count)],{type:'image/png'}));el.src=el.__url;
  if(previous)URL.revokeObjectURL(previous);
});
EM_JS(void,LayoutLogo,(emscripten::EM_VAL handle,int x,int y,int width,int height),{
  const el=Emval.toValue(Number(handle));Object.assign(el.style,{left:x+'px',top:y+'px',width:width+'px',height:height+'px'});
});
EM_JS(void,DisposeLogo,(emscripten::EM_VAL handle),{const el=Emval.toValue(Number(handle));if(el.__url)URL.revokeObjectURL(el.__url);});
void EditorWebLogo::OnLoad(){
  auto* window=static_cast<ui::web::WebDesktopWindowPresenter*>(window_presenter.operator->());element_=CreateLogo(control_id);
  ui::web::AppendDomChild(window->ClientMountHandle(),element_);window->RegisterChildControl(element_,control_id);OnModelChanged();
}
void EditorWebLogo::OnModelChanged(){
  auto const& value=*control->image;
  if(value.obj_id!=image_||value.revision!=revision_){SetLogo(element_,value.png.data(),static_cast<unsigned>(value.png.size()));image_=value.obj_id;revision_=value.revision;}
  auto frame=window_presenter->ResolveChildLayout({0,0,64,64,control_id});LayoutLogo(element_,frame.x,frame.y,frame.width,frame.height);
}
void EditorWebLogo::OnUnload(){
  static_cast<ui::web::WebDesktopWindowPresenter*>(window_presenter.operator->())->UnregisterChildControl(element_);
  DisposeLogo(element_);ui::web::RemoveDomNode(element_);ui::web::ReleaseOwnedEmvalHandle(element_);element_=nullptr;
}
}
