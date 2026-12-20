#ifndef APPTRAVERSE_SHARED_EDITOR_PUSH_EVENT_SUPPLY_H_
#define APPTRAVERSE_SHARED_EDITOR_PUSH_EVENT_SUPPLY_H_

#include <cstddef>
#include <cstdint>

#include "apptraverse/embedded_distilled_domain.h"

namespace apptraverse {
namespace embedded_distilled {
namespace shared_editor_push_events {

inline constexpr std::uint8_t kEmptyLayerByte = 0;

inline constexpr std::uint8_t kLayerBytes0[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x01, 0x00, 0x38, 0x96, 0xfc, 0x82,
    0xa3, 0xff, 0xff, 0xf6, 0xad, 0xc0, 0x00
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
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6c, 0xdf, 0x4c, 0x7b, 0xff,
    0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr ae::ObjId::Type kSupplyConstantIds[] = {1, 2};

inline constexpr apptraverse::EmbeddedDistilledLayerRecord kLayers[] = {
    {1u, 508090268u, static_cast<std::uint8_t>(0u), kLayerBytes0, sizeof(kLayerBytes0), 5},
    {1u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes1, sizeof(kLayerBytes1), 5},
    {2u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes2, sizeof(kLayerBytes2), 5},
    {2u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2u, 3976293306u, static_cast<std::uint8_t>(0u), kLayerBytes4, sizeof(kLayerBytes4), 14},
};

inline constexpr apptraverse::EmbeddedDistilledSupply kSupplyConstants = {kSupplyConstantIds, 2};

inline constexpr apptraverse::EmbeddedObjectScopeRecord kObjectScopes[] = {
    {1u, 1u, 0u, true},
    {2u, 1u, 0u, true},
};

inline constexpr apptraverse::EmbeddedDistilledGraph kEmbeddedGraph = {1u, kSupplyConstants, kLayers, 5, kObjectScopes, 2, apptraverse::DecodeEmbeddedDistilledLayer};

}  // namespace shared_editor_push_events
}  // namespace embedded_distilled
}  // namespace apptraverse

#endif  // APPTRAVERSE_SHARED_EDITOR_PUSH_EVENT_SUPPLY_H_
