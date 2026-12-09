#include "editor_linux_presenter.h"
#include <cstdlib>
#include "../../update_lab/bitmap_cache.h"
#include <cstring>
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
    update_lab::CachedBitmap cached;
    if(!update_lab::ReadCachedBitmap(bitmap_profile,image.obj_id.id(),image.revision,cached))std::abort();
    auto* pixels=gdk_pixbuf_new(GDK_COLORSPACE_RGB,TRUE,8,cached.width,cached.height);if(!pixels)std::abort();
    auto* destination=gdk_pixbuf_get_pixels(pixels);auto stride=gdk_pixbuf_get_rowstride(pixels);
    for(unsigned y=0;y<cached.height;++y)for(unsigned x=0;x<cached.width;++x){
      auto const* source=cached.pixels.data()+y*cached.stride+x*4;auto* target=destination+y*stride+x*4;
      target[0]=source[2];target[1]=source[1];target[2]=source[0];target[3]=source[3];
    }
    auto* scaled=gdk_pixbuf_scale_simple(pixels,64,64,GDK_INTERP_BILINEAR);
    gtk_image_set_from_pixbuf(GTK_IMAGE(image_),scaled);g_object_unref(scaled);g_object_unref(pixels);id_=image.obj_id;revision_=image.revision;
  }
  auto frame=window_presenter->ResolveChildLayout({0,0,64,64,control_id});ui::linux::SetClientMountChildFrameIfChanged(image_,frame.x,frame.y,frame.width,frame.height);
}
void EditorLinuxLogo::OnUnload(){
  static_cast<ui::linux::LinuxDesktopWindowPresenter*>(window_presenter.operator->())->UnregisterChildControl(image_);gtk_widget_destroy(image_);image_=nullptr;
}
}
