#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "editor_windows_presenter.h"
#include <commctrl.h>
#include <wincodec.h>
#include <objbase.h>
#include <cstring>
#include <algorithm>
#include "apptraverse/platform/windows/win32_fatal.h"
#include "apptraverse/platform/windows/win_ui_presenters.h"
namespace apptraverse::example::shared_editor::gui {
class EditorWindowsLogo : public EditorLogoPresenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeLogoPresenter",EditorWindowsLogo,EditorLogoPresenter,0)
 protected:EditorWindowsLogo()=default;
 public:
  explicit EditorWindowsLogo(ae::ObjProp p):EditorLogoPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  void OnLoad()override;
  void OnModelChanged()override;
  void OnUnload()override;
 private:
  static LRESULT CALLBACK Paint(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
  HWND hwnd_{};HBITMAP bitmap_{};UINT width_{},height_{};bool com_{};
  ae::ObjId image_id_;unsigned revision_{~0U};
  ui::windows::WinAccessibleName accessible_;
};
APPTRAVERSE_REGISTER(EditorWindowsLogo);
EditorLogoPresenter::ptr CreateWindowsLogo(ae::Domain& domain){return EditorWindowsLogo::ptr::Create(ae::CreateWith{domain});}
namespace {void Require(HRESULT result){if(FAILED(result))FatalWin32("Decode editor Image PNG",static_cast<DWORD>(result));}}
void EditorWindowsLogo::OnLoad(){
  auto parent=static_cast<HWND>(window_presenter->NativeChildParentHandle());
  hwnd_=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_BITMAP,0,0,0,0,parent,
      reinterpret_cast<HMENU>(static_cast<INT_PTR>(control_id)),GetModuleHandleW(nullptr),nullptr);
  if(!hwnd_)FatalWin32("Create editor logo",GetLastError());
  accessible_.Set(hwnd_,"Shared editor logo");
  SetWindowSubclass(hwnd_,Paint,22,reinterpret_cast<DWORD_PTR>(this));
  auto initialized=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);com_=SUCCEEDED(initialized);
  if(FAILED(initialized)&&initialized!=RPC_E_CHANGED_MODE)Require(initialized);
  ui::windows::WinDesktopWindowPresenter::FromNativeWindow(parent)->RegisterChildControl(hwnd_,control_id);
  OnModelChanged();
}
void EditorWindowsLogo::OnModelChanged(){
  auto const& image=*control->image;
  if(image_id_!=image.obj_id||revision_!=image.revision){
    IWICImagingFactory* factory{};IWICBitmapDecoder* decoder{};IWICBitmapFrameDecode* frame{};IWICFormatConverter* converter{};IStream* stream{};
    Require(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
    auto memory=GlobalAlloc(GMEM_MOVEABLE,image.png.size());if(!memory)FatalWin32("Allocate PNG stream",ERROR_OUTOFMEMORY);
    auto* bytes=GlobalLock(memory);if(!bytes)FatalWin32("Lock PNG stream",GetLastError());
    std::memcpy(bytes,image.png.data(),image.png.size());GlobalUnlock(memory);
    Require(CreateStreamOnHGlobal(memory,TRUE,&stream));
    Require(factory->CreateDecoderFromStream(stream,nullptr,WICDecodeMetadataCacheOnLoad,&decoder));
    Require(decoder->GetFrame(0,&frame));Require(factory->CreateFormatConverter(&converter));
    Require(converter->Initialize(frame,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    Require(converter->GetSize(&width_,&height_));
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=width_;info.bmiHeader.biHeight=-static_cast<LONG>(height_);
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* pixels{};auto bitmap=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!bitmap)FatalWin32("Create logo bitmap",GetLastError());
    Require(converter->CopyPixels(nullptr,width_*4,width_*height_*4,static_cast<BYTE*>(pixels)));
    if(bitmap_)DeleteObject(bitmap_);bitmap_=bitmap;
    converter->Release();frame->Release();decoder->Release();stream->Release();factory->Release();
    image_id_=image.obj_id;revision_=image.revision;
  }
  InvalidateRect(hwnd_,nullptr,TRUE);
}
LRESULT CALLBACK EditorWindowsLogo::Paint(HWND hwnd,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR opaque){
  if(message!=WM_PAINT)return DefSubclassProc(hwnd,message,w,l);
  auto& self=*reinterpret_cast<EditorWindowsLogo*>(opaque);PAINTSTRUCT paint{};auto dc=BeginPaint(hwnd,&paint);RECT rect{};GetClientRect(hwnd,&rect);
  FillRect(dc,&rect,GetSysColorBrush(COLOR_WINDOW));
  if(self.bitmap_){auto source=CreateCompatibleDC(dc);auto previous=SelectObject(source,self.bitmap_);
    int size=std::min(rect.right,rect.bottom);BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    AlphaBlend(dc,(rect.right-size)/2,(rect.bottom-size)/2,size,size,source,0,0,self.width_,self.height_,blend);
    SelectObject(source,previous);DeleteDC(source);}
  EndPaint(hwnd,&paint);return 0;
}
void EditorWindowsLogo::OnUnload(){
  ui::windows::WinDesktopWindowPresenter::FromNativeWindow(GetParent(hwnd_))->UnregisterChildControl(hwnd_);
  accessible_.Clear(hwnd_);RemoveWindowSubclass(hwnd_,Paint,22);DestroyWindow(hwnd_);hwnd_=nullptr;
  if(bitmap_)DeleteObject(bitmap_);bitmap_=nullptr;if(com_)CoUninitialize();com_=false;
}
}
