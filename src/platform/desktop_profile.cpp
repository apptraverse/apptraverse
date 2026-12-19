#include "desktop_profile_base.h"

#include <utility>

namespace apptraverse {

std::optional<std::filesystem::path> DesktopProfileDirectory(
    std::filesystem::path const& application, DesktopProfileKind kind) {
  if (application.empty() || application != application.filename() ||
      application == "." || application == "..") {
    return std::nullopt;
  }
  auto base = detail::DesktopProfileBase(kind);
  if (!base || !base->is_absolute()) return std::nullopt;
  *base /= "AppTraverse";
  *base /= application;
  if (kind == DesktopProfileKind::Local) *base /= "local";
  return base;
}

std::optional<DesktopProfileDirectories> ResolveDesktopProfile(
    std::filesystem::path const& application) {
  auto user = DesktopProfileDirectory(application, DesktopProfileKind::User);
  auto local = DesktopProfileDirectory(application, DesktopProfileKind::Local);
  if (!user || !local) return std::nullopt;
  return DesktopProfileDirectories{std::move(*user), std::move(*local)};
}

}  // namespace apptraverse
