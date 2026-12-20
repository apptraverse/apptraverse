#pragma once
#include "state_package.h"
namespace update_lab {
struct Installation {
  std::string phase, active, previous, candidate;
  unsigned active_version, candidate_version;
  AE_REFLECT_MEMBERS(phase, active, previous, candidate, active_version, candidate_version)
};
// One compressed executable component delivers the matching application/tool pair.
// Historical kind=2 executable-only components remain readable.
struct ExecutableBundle {
  Bytes application, bitmap_helper;
  AE_REFLECT_MEMBERS(application, bitmap_helper)
};
std::string BitmapHelperName();
std::string BitmapHelperName(std::string_view binary_basename);
fs::path ExecutableDirectory();
// Replaces inactive local E slots atomically; the running directory is protected.
bool InstallExecutableFiles(fs::path const& directory, Bytes const&, unsigned version);
bool InstallExecutableFiles(fs::path const& directory, Bytes const&, unsigned version,
                            std::string_view binary_basename);
bool PrepareBitmapCache(fs::path const& profile, InstalledImage const&, fs::path const& helper);
bool BindApplication(fs::path const&, std::string const& app);
fs::path Cache(fs::path const& profile);
bool HasCachedComponent(fs::path const& cache, std::string const& id);
bool LoadCachedState(fs::path const& cache, std::string const& id, ae::RamDomainStorage&, unsigned& revision);
bool SaveCachedState(fs::path const& cache, std::string const& id, ae::RamDomainStorage const&, unsigned revision);
bool ReadInstalled(fs::path const&, InstalledImage&);
bool WriteInstalled(fs::path const&, InstalledImage const&);
bool LoadInstallation(fs::path const&, Installation&);
bool SaveInstallation(fs::path const&, Installation const&);
bool CreateRollbackFloor(fs::path const& installation, unsigned release);
bool RememberLocalRelease(fs::path const& installation, InstalledImage const&);
bool ReadLocalRelease(fs::path const& installation, fs::path const& profile,
                      unsigned release, InstalledImage&);
std::vector<unsigned> LocalRollbackReleases(fs::path const& installation, fs::path const& profile, unsigned current);
bool StageLocalRelease(fs::path const& installation, fs::path const& profile, InstalledImage const&);
bool SnapshotProfile(fs::path const& installation, fs::path const& profile);
bool RefreshStagedLocalState(fs::path const& installation, fs::path const& profile);
bool RestoreProfile(fs::path const& installation, fs::path const& profile);
bool StageExecutable(fs::path const& installation, fs::path const& profile, Bytes const&, unsigned version);
bool StageExecutable(fs::path const& installation, fs::path const& profile, Bytes const&, unsigned version,
                     std::string_view binary_basename);
}
