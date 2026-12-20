#pragma once

namespace update_lab {
struct NativeTextureCaps {
  unsigned max_texture_size{2048};
  bool bc1_srgb{};
};

NativeTextureCaps ProbeNativeTextureCaps();
}
