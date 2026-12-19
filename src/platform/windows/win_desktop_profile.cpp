#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>

#include "../desktop_profile_base.h"

namespace apptraverse::detail {

std::optional<std::filesystem::path> DesktopProfileBase(DesktopProfileKind kind) {
  auto const& folder = kind == DesktopProfileKind::User ? FOLDERID_RoamingAppData
                                                       : FOLDERID_LocalAppData;
  PWSTR directory = nullptr;
  HRESULT const result = SHGetKnownFolderPath(folder, KF_FLAG_DONT_VERIFY,
                                               nullptr, &directory);
  std::optional<std::filesystem::path> path;
  if (SUCCEEDED(result) && directory) path.emplace(directory);
  CoTaskMemFree(directory);
  return path;
}

}  // namespace apptraverse::detail
