#ifndef APPTRAVERSE_PLATFORM_DESKTOP_PROFILE_BASE_H_
#define APPTRAVERSE_PLATFORM_DESKTOP_PROFILE_BASE_H_

#include "apptraverse/desktop_profile.h"

namespace apptraverse::detail {

std::optional<std::filesystem::path> DesktopProfileBase(DesktopProfileKind kind);

}  // namespace apptraverse::detail

#endif  // APPTRAVERSE_PLATFORM_DESKTOP_PROFILE_BASE_H_
