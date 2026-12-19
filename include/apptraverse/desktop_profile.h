#ifndef APPTRAVERSE_DESKTOP_PROFILE_H_
#define APPTRAVERSE_DESKTOP_PROFILE_H_

#include <filesystem>
#include <optional>

namespace apptraverse {

enum class DesktopProfileKind { User, Local };

struct DesktopProfileDirectories {
  std::filesystem::path user;
  std::filesystem::path local;
};

// Resolve the standard per-user storage directory on a desktop OS. The
// application name is a single stable path component. LOCAL's returned path
// already includes its own final component. No directory is created here.
[[nodiscard]] std::optional<std::filesystem::path> DesktopProfileDirectory(
    std::filesystem::path const& application, DesktopProfileKind kind);
[[nodiscard]] std::optional<DesktopProfileDirectories> ResolveDesktopProfile(
    std::filesystem::path const& application);

}  // namespace apptraverse

#endif  // APPTRAVERSE_DESKTOP_PROFILE_H_
