#include "editor_linux_presenter.h"
#include <cstdlib>
#include "apptraverse/platform/linux/linux_ui_client_mount.h"
#include "apptraverse/platform/linux/linux_ui_window_presenter.h"
namespace apptraverse::example::shared_editor::gui {
class EditorLinuxLogo:public EditorLogoPresenter{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeLogoPresenter",EditorLinuxLogo,EditorLogoPresenter,0)
 protected:EditorLinuxLogo()=default;
 public:
  explicit EditorLinuxLogo(ae::ObjProp p):EditorLogoPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  void OnLoad()override;void OnModelChanged()override;void OnUnload()override;
 private:GtkWidget* image_{};ae::ObjId id_;unsigned revision_{~0U};
};
APPTRAVERSE_REGISTER(EditorLinuxLogo);
EditorLogoPresenter::ptr CreateLinuxLogo(ae::Domain& domain){return EditorLinuxLogo::ptr::Create(ae::CreateWith{domain});}
void EditorLinuxLogo::OnLoad(){
  image_=gtk_image_new();atk_object_set_name(gtk_widget_get_accessible(image_),"Shared editor logo");
  gtk_fixed_put(GTK_FIXED(window_presenter->NativeChildParentHandle()),image_,0,0);gtk_widget_show(image_);
  static_cast<ui::linux::LinuxDesktopWindowPresenter*>(window_presenter.operator->())->RegisterChildControl(image_,control_id);OnModelChanged();
}
void EditorLinuxLogo::OnModelChanged(){
  auto const& image=*control->image;
  if(image.obj_id!=id_||image.revision!=revision_){
    auto* loader=gdk_pixbuf_loader_new();GError* error=nullptr;
    if(!gdk_pixbuf_loader_write(loader,image.png.data(),image.png.size(),&error)||!gdk_pixbuf_loader_close(loader,&error))std::abort();
    auto* scaled=gdk_pixbuf_scale_simple(gdk_pixbuf_loader_get_pixbuf(loader),64,64,GDK_INTERP_BILINEAR);
    gtk_image_set_from_pixbuf(GTK_IMAGE(image_),scaled);g_object_unref(scaled);g_object_unref(loader);id_=image.obj_id;revision_=image.revision;
  }
  auto frame=window_presenter->ResolveChildLayout({0,0,64,64,control_id});ui::linux::SetClientMountChildFrameIfChanged(image_,frame.x,frame.y,frame.width,frame.height);
}
void EditorLinuxLogo::OnUnload(){
  static_cast<ui::linux::LinuxDesktopWindowPresenter*>(window_presenter.operator->())->UnregisterChildControl(image_);gtk_widget_destroy(image_);image_=nullptr;
}
}
