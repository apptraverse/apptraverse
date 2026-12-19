#include <pwd.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <vector>

#include "../desktop_profile_base.h"

namespace apptraverse::detail {
namespace {

std::optional<std::filesystem::path> AbsolutePath(char const* value) {
  if (!value) return std::nullopt;
  std::filesystem::path path{value};
  if (!path.is_absolute()) return std::nullopt;
  return path;
}

std::optional<std::filesystem::path> HomeDirectory() {
  if (auto home = AbsolutePath(std::getenv("HOME"))) return home;
  auto const recommended_size = sysconf(_SC_GETPW_R_SIZE_MAX);
  std::vector<char> buffer(recommended_size > 0 ? recommended_size : 1024);
  passwd account{};
  passwd* match = nullptr;
  while (true) {
    int const result = getpwuid_r(getuid(), &account, buffer.data(), buffer.size(), &match);
    if (result != ERANGE) {
      return result == 0 && match ? AbsolutePath(match->pw_dir) : std::nullopt;
    }
    if (buffer.size() > buffer.max_size() / 2) return std::nullopt;
    buffer.resize(buffer.size() * 2);
  }
}

}  // namespace

std::optional<std::filesystem::path> DesktopProfileBase(DesktopProfileKind kind) {
  bool const user = kind == DesktopProfileKind::User;
  char const* variable = user ? "XDG_DATA_HOME" : "XDG_STATE_HOME";
  if (auto configured = AbsolutePath(std::getenv(variable))) return configured;
  auto home = HomeDirectory();
  if (!home) return std::nullopt;
  return *home / ".local" / (user ? "share" : "state");
}

}  // namespace apptraverse::detail
