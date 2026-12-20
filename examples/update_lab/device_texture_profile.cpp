#include "device_texture_profile.h"

#if defined(_WIN32)
#include <windows.h>
#include <d3d11.h>
#include <string>
#elif defined(__linux__)
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <dlfcn.h>
#include <iterator>
#include <string>
#include <string_view>
#endif

namespace update_lab {
namespace {
#if defined(_WIN32)
NativeTextureCaps Probe() {
  wchar_t system[MAX_PATH];
  auto length = GetSystemDirectoryW(system, MAX_PATH);
  if (!length || length >= MAX_PATH) return {};
  auto path = std::wstring{system, length} + L"\\d3d11.dll";
  auto library = LoadLibraryW(path.c_str());
  if (!library) return {};

  auto create = reinterpret_cast<decltype(&D3D11CreateDevice)>(
      GetProcAddress(library, "D3D11CreateDevice"));
  ID3D11Device* device{};
  D3D_FEATURE_LEVEL level{};
  NativeTextureCaps caps;
  if (create && SUCCEEDED(create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
      nullptr, 0, D3D11_SDK_VERSION, &device, &level, nullptr))) {
    // The SDK default feature-level list includes the Windows 7 levels.
    if (level >= D3D_FEATURE_LEVEL_11_0) caps.max_texture_size = D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION;
    else if (level >= D3D_FEATURE_LEVEL_10_0) caps.max_texture_size = 8192;
    else if (level >= D3D_FEATURE_LEVEL_9_3) caps.max_texture_size = 4096;
    constexpr UINT required = D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE;
    UINT supported{};
    caps.bc1_srgb = SUCCEEDED(device->CheckFormatSupport(DXGI_FORMAT_BC1_UNORM_SRGB, &supported)) &&
        (supported & required) == required;
    device->Release();
  }
  FreeLibrary(library);
  return caps;
}
#elif defined(__linux__)
using EglDisplay = void*;
using EglConfig = void*;
using EglContext = void*;
using EglSurface = void*;
using EglFunction = void (*)();
using EglBoolean = unsigned int;
using EglInt = int;

// The library is optional and the probe only needs this subset of the EGL ABI.
constexpr EglInt kEglNone = 0x3038;
constexpr EglInt kSurfaceType = 0x3033;
constexpr EglInt kPbufferBit = 0x0001;
constexpr EglInt kRenderableType = 0x3040;
constexpr EglInt kOpenGlBit = 0x0008;
constexpr unsigned kOpenGlApi = 0x30A2;
constexpr EglInt kWidth = 0x3057;
constexpr EglInt kHeight = 0x3056;

class EglProbe {
  void* library_{dlopen("libEGL.so.1", RTLD_LAZY | RTLD_LOCAL)};
  EglDisplay display_{};
  EglSurface surface_{};
  EglContext context_{};
  EglBoolean (*terminate_)(EglDisplay){};
  EglBoolean (*destroy_surface_)(EglDisplay, EglSurface){};
  EglBoolean (*destroy_context_)(EglDisplay, EglContext){};
  EglBoolean (*make_current_)(EglDisplay, EglSurface, EglSurface, EglContext){};
  EglFunction (*get_proc_)(char const*){};
  bool initialized_{};

  template<class Function>
  Function Load(char const* name) const { return reinterpret_cast<Function>(dlsym(library_, name)); }

public:
  ~EglProbe() {
    if (context_) make_current_(display_, nullptr, nullptr, nullptr);
    if (context_) destroy_context_(display_, context_);
    if (surface_) destroy_surface_(display_, surface_);
    if (initialized_) terminate_(display_);
    if (library_) dlclose(library_);
  }

  bool Open() {
    if (!library_) return false;
    auto get_display = Load<EglDisplay (*)(void*)>("eglGetDisplay");
    auto initialize = Load<EglBoolean (*)(EglDisplay, EglInt*, EglInt*)>("eglInitialize");
    auto bind_api = Load<EglBoolean (*)(unsigned int)>("eglBindAPI");
    auto choose_config = Load<EglBoolean (*)(EglDisplay, EglInt const*, EglConfig*, EglInt, EglInt*)>("eglChooseConfig");
    auto create_surface = Load<EglSurface (*)(EglDisplay, EglConfig, EglInt const*)>("eglCreatePbufferSurface");
    auto create_context = Load<EglContext (*)(EglDisplay, EglConfig, EglContext, EglInt const*)>("eglCreateContext");
    terminate_ = Load<decltype(terminate_)>("eglTerminate");
    destroy_surface_ = Load<decltype(destroy_surface_)>("eglDestroySurface");
    destroy_context_ = Load<decltype(destroy_context_)>("eglDestroyContext");
    make_current_ = Load<decltype(make_current_)>("eglMakeCurrent");
    get_proc_ = Load<decltype(get_proc_)>("eglGetProcAddress");
    if (!get_display || !initialize || !bind_api || !choose_config || !create_surface ||
        !create_context || !terminate_ || !destroy_surface_ || !destroy_context_ ||
        !make_current_ || !get_proc_) return false;

    display_ = get_display(nullptr);
    if (!display_ || !initialize(display_, nullptr, nullptr)) return false;
    initialized_ = true;
    if (!bind_api(kOpenGlApi)) return false;
    EglConfig config{};
    EglInt count{};
    constexpr EglInt attributes[]{kSurfaceType, kPbufferBit, kRenderableType, kOpenGlBit, kEglNone};
    if (!choose_config(display_, attributes, &config, 1, &count) || !count) return false;
    constexpr EglInt size[]{kWidth, 4, kHeight, 4, kEglNone};
    surface_ = create_surface(display_, config, size);
    if (!surface_) return false;
    constexpr EglInt context_attributes[]{kEglNone};
    context_ = create_context(display_, config, nullptr, context_attributes);
    return context_ && make_current_(display_, surface_, surface_, context_);
  }

  template<class Function>
  Function Gl(char const* name) const { return reinterpret_cast<Function>(get_proc_(name)); }
};

NativeTextureCaps Probe() {
  // Without a graphical session, leave format choice to a probe on the target device.
  if (!std::getenv("DISPLAY") && !std::getenv("WAYLAND_DISPLAY")) return {};
  EglProbe egl;
  if (!egl.Open()) return {};

  auto get_string = egl.Gl<unsigned char const* (*)(unsigned)>("glGetString");
  auto get_integer = egl.Gl<void (*)(unsigned, int*)>("glGetIntegerv");
  auto get_error = egl.Gl<unsigned (*)()>("glGetError");
  auto generate_textures = egl.Gl<void (*)(int, unsigned*)>("glGenTextures");
  auto bind_texture = egl.Gl<void (*)(unsigned, unsigned)>("glBindTexture");
  auto compressed_image = egl.Gl<void (*)(unsigned, int, unsigned, int, int, int, int, void const*)>("glCompressedTexImage2D");
  if (!get_string || !get_integer || !get_error) return {};
  constexpr unsigned renderer = 0x1F01;
  auto name = get_string(renderer);
  if (!name) return {};
  std::string description{reinterpret_cast<char const*>(name)};
  std::transform(description.begin(), description.end(), description.begin(),
                 [](unsigned char value) { return static_cast<char>(std::tolower(value)); });
  constexpr std::string_view software[]{"llvmpipe", "softpipe", "swrast", "software", "swiftshader", "mesa x11"};
  if (std::any_of(std::begin(software), std::end(software), [&](auto value) {
        return description.find(value) != std::string::npos;
      })) return {};

  constexpr unsigned max_texture_size = 0x0D33;
  int limit{};
  get_integer(max_texture_size, &limit);
  if (get_error() || limit <= 0) return {};
  NativeTextureCaps caps{static_cast<unsigned>(std::min(limit, 32768)), false};
  if (!generate_textures || !bind_texture || !compressed_image) return caps;

  constexpr unsigned texture_2d = 0x0DE1;
  constexpr unsigned bc1_srgb = 0x8C4D;  // GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT
  constexpr std::array<unsigned char, 8> opaque_white{0xff, 0xff};
  unsigned texture{};
  generate_textures(1, &texture);
  if (!texture) return caps;
  bind_texture(texture_2d, texture);
  compressed_image(texture_2d, 0, bc1_srgb, 4, 4, 0, 8, opaque_white.data());
  caps.bc1_srgb = get_error() == 0;
  return caps;
}
#else
NativeTextureCaps Probe() { return {}; }
#endif
}

NativeTextureCaps ProbeNativeTextureCaps() {
  static auto const caps = Probe();
  return caps;
}
}
