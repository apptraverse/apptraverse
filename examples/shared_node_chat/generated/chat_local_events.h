#ifndef APPTRAVERSE_EMBEDDED_CHAT_LOCAL_EVENTS_H_
#define APPTRAVERSE_EMBEDDED_CHAT_LOCAL_EVENTS_H_

#include <cstddef>
#include <cstdint>

#include "apptraverse/embedded_distilled_domain.h"

namespace apptraverse {
namespace embedded_distilled {
namespace chat_local_events {

inline constexpr std::uint8_t kEmptyLayerByte = 0;

inline constexpr std::uint8_t kLayerBytes1[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes2[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7f, 0x00, 0x0e, 0x7f,
    0xf9, 0xcb, 0xff, 0xff, 0x7c, 0x20, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes3[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x08, 0x80, 0x30, 0x01, 0xb9, 0x7b,
    0xdf, 0xf9, 0xf4, 0xbd, 0x23, 0x47, 0x43, 0xd2, 0x03, 0x7a, 0x2f, 0x88,
    0x84, 0x26, 0x15, 0xff, 0xff, 0xa1, 0x0e, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes4[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes5[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes6[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes8[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes9[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xc0, 0x54, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes11[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes13[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xc0, 0x54, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes14[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes15[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes17[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7f, 0x00, 0x0e, 0x7f,
    0xf9, 0xcb, 0xff, 0xff, 0x7c, 0x20, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes18[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes20[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0xc0, 0x5c, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes21[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes23[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes25[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0xc0, 0x5c, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr ae::ObjId::Type kSupplyConstantIds[] = {2046820368, 2046820369, 2046820370, 2046820371, 2046820372, 2046820373, 2046820374, 2046820375};

inline constexpr apptraverse::EmbeddedDistilledLayerRecord kLayers[] = {
    {2046820354u, 114303043u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820354u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes1, sizeof(kLayerBytes1), 5},
    {2046820354u, 3486612257u, static_cast<std::uint8_t>(0u), kLayerBytes2, sizeof(kLayerBytes2), 9},
    {2046820368u, 352715264u, static_cast<std::uint8_t>(0u), kLayerBytes3, sizeof(kLayerBytes3), 35},
    {2046820368u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes4, sizeof(kLayerBytes4), 5},
    {2046820369u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes5, sizeof(kLayerBytes5), 5},
    {2046820369u, 2372751997u, static_cast<std::uint8_t>(0u), kLayerBytes6, sizeof(kLayerBytes6), 5},
    {2046820369u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820370u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes8, sizeof(kLayerBytes8), 5},
    {2046820370u, 2319080551u, static_cast<std::uint8_t>(0u), kLayerBytes9, sizeof(kLayerBytes9), 8},
    {2046820370u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820371u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes11, sizeof(kLayerBytes11), 5},
    {2046820371u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820371u, 3377175859u, static_cast<std::uint8_t>(0u), kLayerBytes13, sizeof(kLayerBytes13), 8},
    {2046820372u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes14, sizeof(kLayerBytes14), 5},
    {2046820372u, 2502645006u, static_cast<std::uint8_t>(0u), kLayerBytes15, sizeof(kLayerBytes15), 5},
    {2046820372u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820373u, 51209890u, static_cast<std::uint8_t>(0u), kLayerBytes17, sizeof(kLayerBytes17), 9},
    {2046820373u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes18, sizeof(kLayerBytes18), 5},
    {2046820373u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820374u, 1666724651u, static_cast<std::uint8_t>(0u), kLayerBytes20, sizeof(kLayerBytes20), 4},
    {2046820374u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes21, sizeof(kLayerBytes21), 5},
    {2046820374u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820375u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes23, sizeof(kLayerBytes23), 5},
    {2046820375u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2046820375u, 3737704605u, static_cast<std::uint8_t>(0u), kLayerBytes25, sizeof(kLayerBytes25), 4},
};

inline constexpr apptraverse::EmbeddedDistilledSupply kSupplyConstants = {kSupplyConstantIds, 8};

inline constexpr apptraverse::EmbeddedObjectScopeRecord kObjectScopes[] = {
    {2046820354u, 2046820354u, 0u, false},
    {2046820368u, 0u, 0u, true},
    {2046820369u, 0u, 0u, true},
    {2046820370u, 0u, 0u, true},
    {2046820371u, 0u, 0u, true},
    {2046820372u, 0u, 0u, true},
    {2046820373u, 0u, 0u, true},
    {2046820374u, 0u, 0u, true},
    {2046820375u, 0u, 0u, true},
};

inline constexpr apptraverse::EmbeddedDistilledGraph kEmbeddedGraph = {2046820368u, kSupplyConstants, kLayers, 26, kObjectScopes, 9, apptraverse::DecodeEmbeddedDistilledLayer};

}  // namespace chat_local_events
}  // namespace embedded_distilled
}  // namespace apptraverse

#endif  // APPTRAVERSE_EMBEDDED_CHAT_LOCAL_EVENTS_H_
