#ifndef APPTRAVERSE_SHARED_EDITOR_MAILBOX_EVENT_SUPPLY_H_
#define APPTRAVERSE_SHARED_EDITOR_MAILBOX_EVENT_SUPPLY_H_

#include <cstddef>
#include <cstdint>

#include "apptraverse/embedded_distilled_domain.h"

namespace apptraverse {
namespace embedded_distilled {
namespace shared_editor_mailbox_events {

inline constexpr std::uint8_t kEmptyLayerByte = 0;

inline constexpr std::uint8_t kLayerBytes0[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x01, 0x00, 0x38, 0x96, 0xe9, 0xa7,
    0x9a, 0xfe, 0x4c, 0xa6, 0xaa, 0x37, 0xff, 0xff, 0xe0, 0xfc, 0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes1[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes2[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes4[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6d, 0x5f, 0x4a, 0x7b, 0xff,
    0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes5[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes7[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6e, 0x0d, 0x4f, 0xc3, 0xdf,
    0xff, 0xff, 0x80, 0x02, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes8[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6e, 0x03, 0x4f, 0xeb, 0xdf,
    0xff, 0xff, 0x80, 0x02, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes9[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr ae::ObjId::Type kSupplyConstantIds[] = {1, 2, 3, 4};

inline constexpr apptraverse::EmbeddedDistilledLayerRecord kLayers[] = {
    {1u, 303306531u, static_cast<std::uint8_t>(0u), kLayerBytes0, sizeof(kLayerBytes0), 15},
    {1u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes1, sizeof(kLayerBytes1), 5},
    {2u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes2, sizeof(kLayerBytes2), 5},
    {2u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2u, 3233182865u, static_cast<std::uint8_t>(0u), kLayerBytes4, sizeof(kLayerBytes4), 16},
    {3u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes5, sizeof(kLayerBytes5), 5},
    {3u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {3u, 3816521501u, static_cast<std::uint8_t>(0u), kLayerBytes7, sizeof(kLayerBytes7), 26},
    {4u, 659543284u, static_cast<std::uint8_t>(0u), kLayerBytes8, sizeof(kLayerBytes8), 21},
    {4u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes9, sizeof(kLayerBytes9), 5},
    {4u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
};

inline constexpr apptraverse::EmbeddedDistilledSupply kSupplyConstants = {kSupplyConstantIds, 4};

inline constexpr apptraverse::EmbeddedObjectScopeRecord kObjectScopes[] = {
    {1u, 1u, 0u, true},
    {2u, 1u, 0u, true},
    {3u, 1u, 0u, true},
    {4u, 1u, 0u, true},
};

inline constexpr apptraverse::EmbeddedDistilledGraph kEmbeddedGraph = {1u, kSupplyConstants, kLayers, 11, kObjectScopes, 4, apptraverse::DecodeEmbeddedDistilledLayer};

}  // namespace shared_editor_mailbox_events
}  // namespace embedded_distilled
}  // namespace apptraverse

#endif  // APPTRAVERSE_SHARED_EDITOR_MAILBOX_EVENT_SUPPLY_H_
