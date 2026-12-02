#include "object_storage_compression.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

#include <LzmaDec.h>
#include <LzmaEnc.h>
#include <lz4.h>
#include "object_storage_config.h"

namespace apptraverse::storage_compression {
namespace {

void* Allocate(ISzAllocPtr, std::size_t size) { return std::malloc(size); }
void Free(ISzAllocPtr, void* memory) { std::free(memory); }
constexpr ISzAlloc kAllocator{Allocate, Free};

template <int Codec>
bool Compress(Input input, Bytes& output) {
  if constexpr (Codec == AE_OBJECTS_CODEC_LZMA) {
    return CompressLzma(input, output);
  } else if constexpr (Codec == AE_OBJECTS_CODEC_LZ4) {
    if (input.size() > LZ4_MAX_INPUT_SIZE) return false;
    auto const size = static_cast<int>(input.size());
    output.resize(LZ4_compressBound(size));
    auto const written = LZ4_compress_default(
        reinterpret_cast<char const*>(input.data()),
        reinterpret_cast<char*>(output.data()), size,
        static_cast<int>(output.size()));
    if (written <= 0) return false;
    output.resize(written);
    return true;
  } else {
    static_assert(Codec == AE_OBJECTS_CODEC_NONE,
                  "Unknown object storage codec in user_config.h");
    output.assign(input.begin(), input.end());
    return true;
  }
}

template <int Codec>
bool Expand(Input input, Output output) {
  if constexpr (Codec == AE_OBJECTS_CODEC_LZMA) {
    return ExpandLzma(input, output);
  } else if constexpr (Codec == AE_OBJECTS_CODEC_LZ4) {
    if (input.size() > std::numeric_limits<int>::max() ||
        output.size() > std::numeric_limits<int>::max()) return false;
    return LZ4_decompress_safe(reinterpret_cast<char const*>(input.data()),
                              reinterpret_cast<char*>(output.data()),
                              static_cast<int>(input.size()),
                              static_cast<int>(output.size())) ==
           static_cast<int>(output.size());
  } else {
    static_assert(Codec == AE_OBJECTS_CODEC_NONE,
                  "Unknown object storage codec in user_config.h");
    if (input.size() != output.size()) return false;
    std::copy(input.begin(), input.end(), output.begin());
    return true;
  }
}

}  // namespace

bool CompressLzma(Input input, Bytes& output) {
  CLzmaEncProps props;
  LzmaEncProps_Init(&props);
  props.level = 9;
  props.fb = 273;
  props.numThreads = 1;
  props.reduceSize = input.size();
  SizeT capacity = input.size() + input.size() / 3 + 128;
  const std::uint8_t empty{};
  output.resize(LZMA_PROPS_SIZE + capacity);
  SizeT properties = LZMA_PROPS_SIZE;
  auto const status = LzmaEncode(
      output.data() + LZMA_PROPS_SIZE, &capacity,
      input.empty() ? &empty : input.data(), input.size(), &props,
      output.data(), &properties, 1, nullptr, &kAllocator, &kAllocator);
  if (status != SZ_OK || properties != LZMA_PROPS_SIZE) return false;
  output.resize(properties + capacity);
  return true;
}

bool ExpandLzma(Input input, Output output) {
  if (input.size() <= LZMA_PROPS_SIZE) return false;
  SizeT consumed = input.size() - LZMA_PROPS_SIZE;
  SizeT produced = output.size();
  std::uint8_t empty{};
  ELzmaStatus status;
  auto const result = LzmaDecode(
      output.empty() ? &empty : output.data(), &produced,
      input.data() + LZMA_PROPS_SIZE, &consumed, input.data(), LZMA_PROPS_SIZE,
      LZMA_FINISH_END, &status, &kAllocator);
  return result == SZ_OK && status == LZMA_STATUS_FINISHED_WITH_MARK &&
         consumed == input.size() - LZMA_PROPS_SIZE && produced == output.size();
}

bool CompressEmbedded(Input input, Bytes& output) {
  return Compress<AE_OBJECTS_EMBEDDED_COMPRESSION>(input, output);
}
bool ExpandEmbedded(Input input, Output output) {
  return Expand<AE_OBJECTS_EMBEDDED_COMPRESSION>(input, output);
}
bool CompressPersistence(Input input, Bytes& output) {
  return Compress<AE_OBJECTS_PERSISTENCE_COMPRESSION>(input, output);
}
bool ExpandPersistence(Input input, Output output) {
  return Expand<AE_OBJECTS_PERSISTENCE_COMPRESSION>(input, output);
}

}  // namespace apptraverse::storage_compression
