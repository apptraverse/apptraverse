#ifndef APPTRAVERSE_SHARED_EDITOR_SESSION_EVENT_SUPPLY_H_
#define APPTRAVERSE_SHARED_EDITOR_SESSION_EVENT_SUPPLY_H_

#include <cstddef>
#include <cstdint>

#include "apptraverse/embedded_distilled_domain.h"

namespace apptraverse {
namespace embedded_distilled {
namespace shared_editor_session_events {

inline constexpr std::uint8_t kEmptyLayerByte = 0;

inline constexpr std::uint8_t kLayerBytes0[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x84, 0x84, 0x17, 0x39, 0xe1,
    0xab, 0x3b, 0x20, 0x9c, 0x79, 0xce, 0xf7, 0xed, 0x21, 0x6f, 0x5f, 0xff,
    0xff, 0xfc, 0x75, 0x00, 0x00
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
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xde, 0x21, 0x36,
    0x8c, 0x62, 0x5f, 0xff, 0xff, 0xd8, 0x5a, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes5[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes7[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6e, 0x11, 0x4f, 0xb3, 0xdf,
    0xff, 0xff, 0x80, 0x02, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes8[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes10[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6a, 0x7e, 0xbc, 0x16, 0xeb,
    0x9c, 0xeb, 0xff, 0xff, 0xc0, 0x11, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes11[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr std::uint8_t kLayerBytes13[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7f, 0x00, 0x0e, 0x7f,
    0xf9, 0xcb, 0xff, 0xff, 0x7c, 0x20, 0x00, 0x00
};

inline constexpr std::uint8_t kLayerBytes15[] = {
    0x5d, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x68, 0x7e, 0xfe, 0xfd, 0x7b,
    0xff, 0xff, 0xf0, 0x00, 0x40, 0x00
};

inline constexpr ae::ObjId::Type kSupplyConstantIds[] = {2113933312, 2113933313, 2113933314, 2113933315, 2113933316, 2113933317};

inline constexpr apptraverse::EmbeddedDistilledLayerRecord kLayers[] = {
    {2113933312u, 421866944u, static_cast<std::uint8_t>(0u), kLayerBytes0, sizeof(kLayerBytes0), 25},
    {2113933312u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes1, sizeof(kLayerBytes1), 5},
    {2113933313u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes2, sizeof(kLayerBytes2), 5},
    {2113933313u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2113933313u, 3527273918u, static_cast<std::uint8_t>(0u), kLayerBytes4, sizeof(kLayerBytes4), 33},
    {2113933314u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes5, sizeof(kLayerBytes5), 5},
    {2113933314u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2113933314u, 2850236739u, static_cast<std::uint8_t>(0u), kLayerBytes7, sizeof(kLayerBytes7), 28},
    {2113933315u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes8, sizeof(kLayerBytes8), 5},
    {2113933315u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2113933315u, 3469392175u, static_cast<std::uint8_t>(0u), kLayerBytes10, sizeof(kLayerBytes10), 17},
    {2113933316u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes11, sizeof(kLayerBytes11), 5},
    {2113933316u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2113933316u, 4098419173u, static_cast<std::uint8_t>(0u), kLayerBytes13, sizeof(kLayerBytes13), 9},
    {2113933317u, 2138637600u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
    {2113933317u, 2178182515u, static_cast<std::uint8_t>(0u), kLayerBytes15, sizeof(kLayerBytes15), 5},
    {2113933317u, 2738482936u, static_cast<std::uint8_t>(0u), &kEmptyLayerByte, 0},
};

inline constexpr apptraverse::EmbeddedDistilledSupply kSupplyConstants = {kSupplyConstantIds, 6};

inline constexpr apptraverse::EmbeddedObjectScopeRecord kObjectScopes[] = {
    {2113933312u, 2113933312u, 0u, true},
    {2113933313u, 2113933313u, 2113933312u, true},
    {2113933314u, 2113933314u, 2113933312u, true},
    {2113933315u, 2113933315u, 2113933312u, true},
    {2113933316u, 2113933316u, 2113933312u, true},
    {2113933317u, 2113933317u, 2113933312u, true},
};

inline constexpr apptraverse::EmbeddedDistilledGraph kEmbeddedGraph = {2113933312u, kSupplyConstants, kLayers, 17, kObjectScopes, 6, apptraverse::DecodeEmbeddedDistilledLayer};

}  // namespace shared_editor_session_events
}  // namespace embedded_distilled
}  // namespace apptraverse

#endif  // APPTRAVERSE_SHARED_EDITOR_SESSION_EVENT_SUPPLY_H_
