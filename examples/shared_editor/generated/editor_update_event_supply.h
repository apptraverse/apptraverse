#ifndef APPTRAVERSE_SHARED_EDITOR_UPDATE_EVENT_SUPPLY_H_
#define APPTRAVERSE_SHARED_EDITOR_UPDATE_EVENT_SUPPLY_H_

#include <cstddef>
#include <cstdint>

#include "apptraverse/embedded_distilled_domain.h"

namespace apptraverse {
namespace embedded_distilled {
namespace editor_update_events {

inline constexpr std::uint8_t kEmptyLayerByte = 0;

inline constexpr std::uint8_t kLayerBytes0[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x10, 0x80, 0x00, 0x9d, 0x19, 0x13,
    0xfb, 0xf9, 0xaa, 0xe7, 0xa1, 0x2b, 0x4d, 0xff, 0xff, 0xf9, 0x23, 0x20,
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

inline constexpr std::uint8_t kLayerBytes4[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6e, 0xad, 0x4d, 0x43, 0xdf,
    0xff, 0xff, 0x80, 0x02, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes5[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0xc0, 0x5c, 0xf7, 0xff,
    0xff, 0xe0, 0x00, 0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes6[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes8[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6d, 0x7e, 0xda, 0x84, 0x2b,
    0x1e, 0x1a, 0x26, 0xfb, 0x5f, 0x22, 0x59, 0x13, 0xff, 0xff, 0xf4, 0xf2,
    0x80, 0x00
};

inline constexpr std::uint8_t kLayerBytes9[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr ae::ObjId::Type kSupplyConstantIds[] = {2116223008, 2116223009, 2116223010, 2116223011};

inline constexpr apptraverse::EmbeddedDistilledLayerRecord kLayers[] = {
    {2116223008u, 907565553u, static_cast<std::uint8_t>(0u), kLayerBytes0, sizeof(kLayerBytes0), 15},
    {2116223008u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes1, sizeof(kLayerBytes1), 5},
    {2116223009u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes2, sizeof(kLayerBytes2), 5},
    {2116223009u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2116223009u, 2758220954u, static_cast<std::uint8_t>(0u), kLayerBytes4, sizeof(kLayerBytes4), 106},
    {2116223010u, 1995750416u, static_cast<std::uint8_t>(0u), kLayerBytes5, sizeof(kLayerBytes5), 4},
    {2116223010u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes6, sizeof(kLayerBytes6), 5},
    {2116223010u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2116223011u, 1078634545u, static_cast<std::uint8_t>(0u), kLayerBytes8, sizeof(kLayerBytes8), 37},
    {2116223011u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes9, sizeof(kLayerBytes9), 5},
    {2116223011u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
};

inline constexpr apptraverse::EmbeddedDistilledSupply kSupplyConstants = {kSupplyConstantIds, 4};

inline constexpr apptraverse::EmbeddedObjectScopeRecord kObjectScopes[] = {
    {2116223008u, 2116223008u, 0u, true},
    {2116223009u, 2116223009u, 2116223008u, true},
    {2116223010u, 2116223010u, 2116223008u, true},
    {2116223011u, 2116223011u, 2116223008u, true},
};

inline constexpr apptraverse::EmbeddedDistilledGraph kEmbeddedGraph = {2116223008u, kSupplyConstants, kLayers, 11, kObjectScopes, 4, apptraverse::DecodeEmbeddedDistilledLayer};

}  // namespace editor_update_events
}  // namespace embedded_distilled
}  // namespace apptraverse

#endif  // APPTRAVERSE_SHARED_EDITOR_UPDATE_EVENT_SUPPLY_H_
