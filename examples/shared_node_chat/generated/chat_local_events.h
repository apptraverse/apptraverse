#ifndef APPTRAVERSE_EMBEDDED_CHAT_LOCAL_EVENTS_H_
#define APPTRAVERSE_EMBEDDED_CHAT_LOCAL_EVENTS_H_

#include <cstddef>
#include <cstdint>

#include "apptraverse/embedded_distilled_domain.h"

namespace apptraverse {
namespace embedded_distilled {
namespace chat_local_events {

inline constexpr std::uint8_t kEmptyLayerByte = 0;

inline constexpr std::uint8_t kLayerBytes0[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x08, 0x80, 0x30, 0x01, 0xb9, 0x7b,
    0xdf, 0xf9, 0xf4, 0xbe, 0x5e, 0x8c, 0xc7, 0xff, 0xff, 0x53, 0xb0, 0x00,
    0x00
};

inline constexpr std::uint8_t kLayerBytes1[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes2[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes3[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes5[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes6[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xc0, 0x54, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes8[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes10[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xc0, 0x54, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr ae::ObjId::Type kSupplyConstantIds[] = {2046820368, 2046820369, 2046820370, 2046820371};

inline constexpr apptraverse::EmbeddedDistilledLayerRecord kLayers[] = {
    {2046820368u, 352715264u, static_cast<std::uint8_t>(0u), kLayerBytes0, sizeof(kLayerBytes0), 15},
    {2046820368u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes1, sizeof(kLayerBytes1), 5},
    {2046820369u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes2, sizeof(kLayerBytes2), 5},
    {2046820369u, 2372751997u, static_cast<std::uint8_t>(0u), kLayerBytes3, sizeof(kLayerBytes3), 5},
    {2046820369u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820370u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes5, sizeof(kLayerBytes5), 5},
    {2046820370u, 2319080551u, static_cast<std::uint8_t>(0u), kLayerBytes6, sizeof(kLayerBytes6), 8},
    {2046820370u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820371u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes8, sizeof(kLayerBytes8), 5},
    {2046820371u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820371u, 3377175859u, static_cast<std::uint8_t>(0u), kLayerBytes10, sizeof(kLayerBytes10), 8},
};

inline constexpr apptraverse::EmbeddedDistilledSupply kSupplyConstants = {kSupplyConstantIds, 4};

inline constexpr apptraverse::EmbeddedObjectScopeRecord kObjectScopes[] = {
    {2046820368u, 0u, 0u, true},
    {2046820369u, 0u, 0u, true},
    {2046820370u, 0u, 0u, true},
    {2046820371u, 0u, 0u, true},
};

inline constexpr apptraverse::EmbeddedDistilledGraph kEmbeddedGraph = {2046820368u, kSupplyConstants, kLayers, 11, kObjectScopes, 4, apptraverse::DecodeEmbeddedDistilledLayer};

}  // namespace chat_local_events
}  // namespace embedded_distilled
}  // namespace apptraverse

#endif  // APPTRAVERSE_EMBEDDED_CHAT_LOCAL_EVENTS_H_
