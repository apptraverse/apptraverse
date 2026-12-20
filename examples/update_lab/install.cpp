#include "install.h"
#include <cerrno>
#include <charconv>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif
namespace update_lab {
std::string BitmapHelperName() {
#ifdef _WIN32
  return "update_lab_bitmap_cache.exe";
#else
  return "update_lab_bitmap_cache";
#endif
}
std::string BitmapHelperName(std::string_view basename) {
  if (basename.empty()) return BitmapHelperName();
#ifdef _WIN32
  return std::string{basename} + "_bitmap_cache.exe";
#else
  return std::string{basename} + "_bitmap_cache";
#endif
}
fs::path ExecutableDirectory() {
#ifdef _WIN32
  std::wstring value(32768, 0);
  auto size = GetModuleFileNameW(nullptr, value.data(), static_cast<DWORD>(value.size()));
  if (!size || size == value.size()) return {};
  value.resize(size); return fs::path{value}.parent_path();
#else
  std::string value(32768, 0);
  auto size = readlink("/proc/self/exe", value.data(), value.size());
  if (size <= 0 || static_cast<std::size_t>(size) == value.size()) return {};
  value.resize(static_cast<std::size_t>(size)); return fs::path{value}.parent_path();
#endif
}
namespace {
bool InstallFile(fs::path const& path, Bytes const& bytes) {
  Bytes existing;
  if (fs::exists(path) && !ReadFile(path, existing)) return false;
  // An inactive slot may contain an older local build of the same E. Replace
  // each file atomically; the slot is not staged until the whole pair is ready.
  if ((!fs::exists(path) || existing != bytes) && !AtomicWrite(path, bytes)) return false;
#ifndef _WIN32
  std::error_code ec;
  fs::permissions(path, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec,
      fs::perm_options::add, ec);
  if (ec) return false;
#endif
  return true;
}
}
bool InstallExecutableFiles(fs::path const& directory, Bytes const& bytes, unsigned version) {
  return InstallExecutableFiles(directory, bytes, version, {});
}
bool InstallExecutableFiles(fs::path const& directory, Bytes const& bytes, unsigned version,
                             std::string_view binary_basename) {
  std::error_code ec;
  auto target = fs::weakly_canonical(directory, ec);
  if (ec) return false;
  auto current = ExecutableDirectory();
  if (current.empty()) return false;
  auto executing = fs::weakly_canonical(current, ec);
  if (ec || target == executing) return false;
  if (fs::exists(target, ec)) {
    bool same = fs::equivalent(target, executing, ec);
    if (ec || same) return false;
  } else if (ec) return false;
  StatePackage package; Bytes raw;
  if (!UnpackRaw(bytes, package, raw) || package.from != version || package.to != version) return false;
  if (package.kind == 2) return InstallFile(directory / BinaryName(binary_basename), raw);
  ExecutableBundle bundle;
  return package.kind == 3 && Decode(raw, bundle) && !bundle.application.empty() && !bundle.bitmap_helper.empty() &&
      InstallFile(directory / BitmapHelperName(binary_basename), bundle.bitmap_helper) &&
      InstallFile(directory / BinaryName(binary_basename), bundle.application);
}
bool PrepareBitmapCache(fs::path const& profile, InstalledImage const& image, fs::path const& helper) {
  auto descriptor = profile / "local" / "bitmap-input.bin";
  if (!fs::is_regular_file(helper) || !AtomicWrite(descriptor, EncodeInstalledImage(image))) return false;
#ifdef _WIN32
  auto quote = [](std::wstring const& value) {
    std::wstring out{L"\""}; unsigned slashes = 0;
    for (auto c : value) {
      if (c == L'\\') { ++slashes; continue; }
      if (c == L'"') { out.append(slashes * 2 + 1, L'\\'); out += c; }
      else { out.append(slashes, L'\\'); out += c; }
      slashes = 0;
    }
    out.append(slashes * 2, L'\\'); return out + L'"';
  };
  auto command = quote(helper.wstring()) + L" --profile " + quote(profile.wstring()) +
      L" --descriptor " + quote(descriptor.wstring());
  STARTUPINFOW startup{}; startup.cb = sizeof startup; PROCESS_INFORMATION child{};
  if (!CreateProcessW(helper.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
      nullptr, helper.parent_path().c_str(), &startup, &child)) return false;
  CloseHandle(child.hThread);
  auto wait = WaitForSingleObject(child.hProcess, INFINITE);
  DWORD code = 1; bool ok = wait == WAIT_OBJECT_0 && GetExitCodeProcess(child.hProcess, &code) && code == 0;
  CloseHandle(child.hProcess); return ok;
#else
  auto child = fork();
  if (child == 0) {
    execl(helper.c_str(), helper.c_str(), "--profile", profile.c_str(), "--descriptor", descriptor.c_str(), static_cast<char*>(nullptr));
    _exit(127);
  }
  if (child < 0) return false;
  int status = 0;
  while (waitpid(child, &status, 0) < 0) { if (errno != EINTR) return false; }
  return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}
bool BindApplication(fs::path const& directory, std::string const& app) {
  auto marker = directory / "application-id";
  Bytes expected{app.begin(), app.end()};
  if (fs::exists(marker)) {
    Bytes existing;
    return ReadFile(marker, existing, 48) && existing == expected;
  }
  if (app.empty()) return true;
  if (fs::exists(directory / "user.bin") || fs::exists(directory / "local/installed.bin") ||
      fs::exists(directory / "installation.bin")) return false;
  return AtomicWrite(marker, expected);
}
fs::path Cache(fs::path const& profile) { return profile / "local" / "packages-lzma1"; }
namespace {
struct LocalSnapshot {
  unsigned revision;
  Bytes native;
  AE_REFLECT_MEMBERS(revision, native)
};
}
bool HasCachedComponent(fs::path const& cache, std::string const& id) {
  return fs::is_regular_file(cache / FileId(id)) || fs::is_regular_file(cache / (id + ".native"));
}
bool LoadCachedState(fs::path const& cache, std::string const& id, ae::RamDomainStorage& storage, unsigned& revision) {
  Bytes bytes;
  auto path = cache / (id + ".native");
  if (!fs::is_regular_file(path))
    return ReadFile(cache / FileId(id), bytes) && ApplyStatePackage(bytes, storage, revision);
  LocalSnapshot snapshot;
  if (!ReadFile(path, bytes) || !Decode(std::move(bytes), snapshot) ||
      !apptraverse::DeserializeNativeStorage(storage, snapshot.native)) return false;
  revision = snapshot.revision;
  return true;
}
bool SaveCachedState(fs::path const& cache, std::string const& id, ae::RamDomainStorage const& storage, unsigned revision) {
  LocalSnapshot snapshot{revision, {}};
  if (!apptraverse::SerializeNativeStorage(storage, snapshot.native)) return false;
  auto bytes = Encode(snapshot);
  return !bytes.empty() && AtomicWrite(cache / (id + ".native"), bytes);
}
bool ReadInstalled(fs::path const& profile, InstalledImage& installed) {
  Bytes bytes;
  return ReadFile(profile / "local" / "installed.bin", bytes) && DecodeInstalledImage(bytes, installed);
}
bool WriteInstalled(fs::path const& profile, InstalledImage const& installed) {
  return AtomicWrite(profile / "local" / "installed.bin", EncodeInstalledImage(installed));
}
bool LoadInstallation(fs::path const& p, Installation& i) {
  Bytes b; return ReadFile(p / "installation.bin", b) && Decode(b, i);
}
bool SaveInstallation(fs::path const& p, Installation const& i) {
  return AtomicWrite(p / "installation.bin", Encode(i));
}
namespace {
fs::path RollbackPoint(fs::path const& install, unsigned release) {
  return install / "release-history" / ("R" + std::to_string(release) + ".bin");
}
bool ReadRollbackFloor(fs::path const& install, unsigned& floor) {
  Bytes bytes;
  return !install.empty() && ReadFile(install / "release-history/first.bin", bytes) && Decode(bytes, floor);
}
bool HasLocalReleaseFiles(fs::path const& install, fs::path const& profile, InstalledImage const& image) {
  auto slot = install / "slots" / ("E" + std::to_string(image.release.executable));
  if (!fs::is_regular_file(slot / BinaryName()) || !HasCachedComponent(Cache(profile), image.release.supply))
    return false;
  if (image.release.supply.starts_with("supply-cache/") && !fs::is_regular_file(slot / BitmapHelperName())) return false;
  if (image.texture && !HasCachedComponent(Cache(profile), image.texture->component)) return false;
  for (auto const& [locale, revision] : image.resources) {
    auto resource = FindLanguage(image.release, locale);
    if (!resource || resource->revision != revision ||
        (!resource->full.empty() && !HasCachedComponent(Cache(profile), resource->full))) return false;
  }
  return true;
}
}
bool CreateRollbackFloor(fs::path const& install, unsigned release) {
  unsigned floor;
  return ReadRollbackFloor(install, floor) ? release >= floor :
      !fs::exists(install / "release-history/first.bin") &&
      AtomicWrite(install / "release-history/first.bin", Encode(release));
}
bool RememberLocalRelease(fs::path const& install, InstalledImage const& image) {
  Installation journal;
  if (install.empty() || !LoadInstallation(install, journal) || journal.phase != "stable") return true;
  return CreateRollbackFloor(install, image.release.id) &&
      AtomicWrite(RollbackPoint(install, image.release.id), EncodeInstalledImage(image));
}
bool ReadLocalRelease(fs::path const& install, fs::path const& profile, unsigned release, InstalledImage& image) {
  unsigned floor;
  Bytes bytes;
  return ReadRollbackFloor(install, floor) && release >= floor &&
      ReadFile(RollbackPoint(install, release), bytes) && DecodeInstalledImage(bytes, image) &&
      image.release.id == release && HasLocalReleaseFiles(install, profile, image);
}
std::vector<unsigned> LocalRollbackReleases(fs::path const& install, fs::path const& profile, unsigned current) {
  std::vector<unsigned> releases;
  unsigned floor;
  if (!ReadRollbackFloor(install, floor) || current <= floor) return releases;
  std::error_code ec;
  fs::directory_iterator entry(install / "release-history", ec), end;
  for (; !ec && entry != end; entry.increment(ec)) {
    if (entry->path().extension() != ".bin") continue;
    auto name = entry->path().stem().string();
    if (!name.starts_with('R')) continue;
    unsigned release;
    auto value = std::from_chars(name.data() + 1, name.data() + name.size(), release);
    if (value.ec != std::errc{} || value.ptr != name.data() + name.size() || release < floor || release >= current)
      continue;
    InstalledImage image;
    if (ReadLocalRelease(install, profile, release, image)) releases.push_back(release);
  }
  return releases;
}
bool StageLocalRelease(fs::path const& install, fs::path const& profile, InstalledImage const& image) {
  Installation journal;
  if (!LoadInstallation(install, journal) || journal.phase != "stable" ||
      !HasLocalReleaseFiles(install, profile, image) || !SnapshotProfile(install, profile)) return false;
  journal.previous = journal.active;
  journal.candidate = "E" + std::to_string(image.release.executable);
  journal.candidate_version = image.release.executable;
  journal.phase = "staged";
  return SaveInstallation(install, journal);
}
bool SnapshotProfile(fs::path const& install, fs::path const& profile) {
  for (auto const& relative : {fs::path{"user.bin"}, fs::path{"local/user.bin"}, fs::path{"local/installed.bin"}}) {
    if (!CopyAtomic(profile / relative, install / "rollback" / relative)) return false;
  }
  return true;
}
bool RefreshStagedLocalState(fs::path const& install, fs::path const& profile) {
  Installation journal;
  return LoadInstallation(install, journal) && journal.phase == "staged" &&
      CopyAtomic(profile / "local/user.bin", install / "rollback/local/user.bin");
}
bool RestoreProfile(fs::path const& install, fs::path const& profile) {
  for (auto const& relative : {fs::path{"user.bin"}, fs::path{"local/user.bin"}, fs::path{"local/installed.bin"}})
    if (!CopyAtomic(install / "rollback" / relative, profile / relative)) return false;
  return AtomicWrite(profile / "local" / "rolled-back", Bytes{'1'});
}
bool StageExecutable(fs::path const& install, fs::path const& profile, Bytes const& bytes, unsigned version) {
  return StageExecutable(install, profile, bytes, version, {});
}
bool StageExecutable(fs::path const& install, fs::path const& profile, Bytes const& bytes, unsigned version,
                       std::string_view binary_basename) {
  Installation i;
  if (!LoadInstallation(install, i)) return false;
  auto slot = "E" + std::to_string(version);
  if (!InstallExecutableFiles(install / "slots" / slot, bytes, version, binary_basename)) return false;
  if (!SnapshotProfile(install, profile)) return false;
  i.previous = i.active; i.candidate = slot; i.candidate_version = version; i.phase = "staged";
  return SaveInstallation(install, i);
}
}
