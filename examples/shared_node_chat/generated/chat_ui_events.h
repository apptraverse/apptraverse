#ifndef APPTRAVERSE_SHARED_CHAT_UI_EVENTS_H_
#define APPTRAVERSE_SHARED_CHAT_UI_EVENTS_H_

#include <cstddef>
#include <cstdint>

#include "apptraverse/embedded_distilled_domain.h"

namespace apptraverse {
namespace embedded_distilled {
namespace shared_chat_ui_events {

inline constexpr std::uint8_t kEmptyLayerByte = 0;

inline constexpr std::uint8_t kLayerBytes0[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes1[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6e, 0x39, 0x4f, 0x13, 0xdf,
    0xff, 0xff, 0x80, 0x02, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes2[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0xc0, 0x5c, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes5[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xc0, 0x54, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes6[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes7[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x0a, 0x8a, 0x0b, 0xd7, 0x5e, 0x5f,
    0xdf, 0xff, 0xff, 0xf7, 0xc2, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes8[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes10[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xc0, 0x54, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes12[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xc0, 0x54, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes13[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes14[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7f, 0x00, 0x0e, 0x7f,
    0xf9, 0xcb, 0xff, 0xff, 0x7c, 0x20, 0x00, 0x00
};

inline constexpr ae::ObjId::Type kSupplyConstantIds[] = {9490, 9492};

inline constexpr apptraverse::EmbeddedDistilledLayerRecord kLayers[] = {
    {9490u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes0, sizeof(kLayerBytes0), 5},
    {9490u, 2200411270u, static_cast<std::uint8_t>(0u), kLayerBytes1, sizeof(kLayerBytes1), 48},
    {9490u, 2200411270u, static_cast<std::uint8_t>(1u), kLayerBytes2, sizeof(kLayerBytes2), 4},
    {9490u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {9491u, 114303043u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {9491u, 1876548589u, static_cast<std::uint8_t>(0u), kLayerBytes5, sizeof(kLayerBytes5), 8},
    {9491u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes6, sizeof(kLayerBytes6), 5},
    {9491u, 3486612257u, static_cast<std::uint8_t>(0u), kLayerBytes7, sizeof(kLayerBytes7), 9},
    {9492u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes8, sizeof(kLayerBytes8), 5},
    {9492u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {9492u, 3945114894u, static_cast<std::uint8_t>(0u), kLayerBytes10, sizeof(kLayerBytes10), 8},
    {9493u, 114303043u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {9493u, 1876548589u, static_cast<std::uint8_t>(0u), kLayerBytes12, sizeof(kLayerBytes12), 8},
    {9493u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes13, sizeof(kLayerBytes13), 5},
    {9493u, 3486612257u, static_cast<std::uint8_t>(0u), kLayerBytes14, sizeof(kLayerBytes14), 9},
};

inline constexpr apptraverse::EmbeddedDistilledSupply kSupplyConstants = {kSupplyConstantIds, 2};

inline constexpr apptraverse::EmbeddedObjectScopeRecord kObjectScopes[] = {
    {9490u, 0u, 0u, true},
    {9491u, 9491u, 0u, false},
    {9492u, 0u, 0u, true},
    {9493u, 9491u, 0u, false},
};

inline constexpr apptraverse::EmbeddedDistilledGraph kEmbeddedGraph = {9490u, kSupplyConstants, kLayers, 15, kObjectScopes, 4, apptraverse::DecodeEmbeddedDistilledLayer};

}  // namespace shared_chat_ui_events
}  // namespace embedded_distilled
}  // namespace apptraverse

#endif  // APPTRAVERSE_SHARED_CHAT_UI_EVENTS_H_
