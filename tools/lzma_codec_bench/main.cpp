#include "object_storage_compression.h"
#include "wire.h"
#include <chrono>
#include <fstream>
#include <iostream>

using apptraverse::storage_compression::Bytes;
namespace {
// Field-only projections of the native PackageRaw/ExecutableBundle wire types.
// Canonical re-encoding and comparison against both supplied original files below
// prove that the measured payload is the actual frozen executable component.
struct Package {
  std::uint32_t kind, from, to;
  std::uint64_t raw_size;
  Bytes compressed;
  AE_REFLECT_MEMBERS(kind, from, to, raw_size, compressed)
};
struct Bundle {
  Bytes application, bitmap_helper;
  AE_REFLECT_MEMBERS(application, bitmap_helper)
};
bool Read(char const* path, Bytes& bytes) {
  std::ifstream in{path, std::ios::binary | std::ios::ate};
  auto size = in.tellg();
  if (!in || size < 0 || size > 256 * 1024 * 1024) return false;
  bytes.resize(static_cast<std::size_t>(size)); in.seekg(0);
  in.read(reinterpret_cast<char*>(bytes.data()), size);
  return static_cast<bool>(in);
}
bool Write(char const* path, Bytes const& bytes) {
  std::ofstream out{path, std::ios::binary};
  out.write(reinterpret_cast<char const*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  out.close(); return static_cast<bool>(out);
}
}
int main(int argc, char** argv) {
  using namespace apptraverse::storage_compression;
  if (argc != 5) {
    std::cerr << "Usage: lzma_bench E0.ats ORIGINAL_EXE ORIGINAL_HELPER OUTPUT.lzma\n";
    return 2;
  }
  Bytes encoded, application, helper;
  if (!Read(argv[1], encoded) || !Read(argv[2], application) || !Read(argv[3], helper)) return 2;
  Package package{};
  if (!update_lab::Decode(encoded, package) || update_lab::Encode(package) != encoded ||
      package.kind != 3 || package.from != 0 || package.to != 0 || package.raw_size > 256 * 1024 * 1024) return 3;
  Bytes raw(static_cast<std::size_t>(package.raw_size));
  bool decoded = ExpandLzma(package.compressed, raw);
  Bundle bundle;
  if (!decoded || !update_lab::Decode(raw, bundle) || update_lab::Encode(bundle) != raw ||
      bundle.application != application || bundle.bitmap_helper != helper) return 3;
  Bytes compressed;
  std::cout << "START input=" << raw.size() << " reference=" << package.compressed.size()
            << " level=9 fb=273 threads=1\n" << std::flush;
  auto start = std::chrono::steady_clock::now();
  bool compressed_ok = CompressLzma(raw, compressed);
  auto duration = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  if (!compressed_ok || !Write(argv[4], compressed)) return 4;
  Bytes expanded(raw.size());
  bool expanded_ok = ExpandLzma(compressed, expanded);
  bool reference_equal = compressed == package.compressed;
  if (!expanded_ok || expanded != raw || !reference_equal) return 5;
  std::cout << "PASS seconds=" << duration << " input=" << raw.size() << " output=" << compressed.size()
            << " windows_reference_equal=true roundtrip=true\n";
}
