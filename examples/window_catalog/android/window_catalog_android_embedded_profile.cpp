#include "window_catalog_android_embedded_profile.h"

#include <cstdlib>
#include <string>
#include <system_error>
#include "aether-objects/obj/obj_id.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/single_file_user_storage.h"
#include "android_log.h"
#include "apptraverse/client_local_state.h"

namespace apptraverse::example::surfaces {
namespace {
[[noreturn]] void FailProfilePath(char const* role,
    std::filesystem::path const& path, std::string const& cause) {
  std::string const message = std::string{"fatal: invalid Android "} + role +
      " path '" + path.string() + "': " + cause + "\n";
  android::LogError(message);
  WriteFatalStderr(message.c_str());
  std::abort();
}

bool IsPrivateDescendant(std::filesystem::path const& root,
                         std::filesystem::path const& path) {
  auto component = path.begin();
  for (auto const& part : root) {
    if (component == path.end() || *component != part) return false;
    ++component;
  }
  return component != path.end();
}

std::filesystem::path ResolvePrivateDirectory(
    std::filesystem::path const& root,
    std::filesystem::path const& relative, char const* role) {
  if (relative.empty() || relative.has_root_path() || relative.is_absolute())
    FailProfilePath(role, relative, "expected a nonempty private relative directory");
  for (auto const& part : relative) {
    if (part == "..")
      FailProfilePath(role, relative, "parent components are not allowed");
  }
  if (relative.native().find(std::filesystem::path::value_type{}) !=
      std::filesystem::path::string_type::npos)
    FailProfilePath(role, relative, "embedded NUL is not allowed");

  auto resolved = root;
  for (auto const& part : relative) {
    if (part.empty() || part == ".") continue;
    resolved /= part;
    std::error_code error;
    auto const status = std::filesystem::symlink_status(resolved, error);
    if (error && error != std::errc::no_such_file_or_directory)
      FailProfilePath(role, relative, error.message());
    // Resolve each existing component, including symlinks. A dangling symlink
    // is an error; a missing ordinary suffix remains private and may be created.
    if (std::filesystem::exists(status)) {
      error.clear();
      resolved = std::filesystem::canonical(resolved, error);
      if (error) FailProfilePath(role, relative, error.message());
      if (!std::filesystem::is_directory(resolved, error) || error)
        FailProfilePath(role, relative, "an existing component is not a directory");
    }
    if (!IsPrivateDescendant(root, resolved))
      FailProfilePath(role, relative, "resolved component leaves private filesDir");
  }
  if (!IsPrivateDescendant(root, resolved))
    FailProfilePath(role, relative, "the private filesDir root is not a profile");
  return resolved;
}
}  // namespace

WindowCatalogAndroidEmbeddedProfile::WindowCatalogAndroidEmbeddedProfile(
    std::filesystem::path const& files_dir,
    std::filesystem::path const& state_subdir,
    std::filesystem::path const& local_seed_subdir) {
  std::error_code root_error;
  auto const private_root = std::filesystem::canonical(files_dir, root_error);
  if (root_error || !std::filesystem::is_directory(private_root, root_error))
    FailProfilePath("filesDir", files_dir,
        root_error ? root_error.message() : "expected an existing directory");
  state_dir = ResolvePrivateDirectory(private_root, state_subdir, "profile");
#if defined(APPTRAVERSE_WINDOW_CATALOG_DEBUG_FRESH)
  std::error_code error;
  std::filesystem::create_directories(state_dir, error);
  if (error) {
    FailProfilePath("development directory", state_dir, error.message());
  }
  for (;;) {
    auto const run = state_dir /
        ("debug-run-" + std::to_string(ae::ObjId::GenerateUnique().id()));
    if (std::filesystem::create_directory(run, error)) {
      state_dir = run / "user";
      break;
    }
    if (error) {
      FailProfilePath("Debug profile", run, error.message());
    }
  }
  local_dir = state_dir / "local";
  android::LogMarker("WINDOW_CATALOG_DEBUG_FRESH_PROFILE=" + state_dir.string());
#else
  local_dir = ResolvePrivateDirectory(private_root,
      state_subdir / "local", "LOCAL profile");
  std::error_code error;
  bool const has_local = std::filesystem::exists(local_dir / "user.bin", error);
  if (error) FailProfilePath("LOCAL profile", local_dir, error.message());
  if (!LoadUserStorageFile(user, state_dir))
    FailProfilePath("USER profile", state_dir, "cannot load user.bin");
  if (!LoadUserStorageFile(local, local_dir))
    FailProfilePath("LOCAL profile", local_dir, "cannot load user.bin");
  if (!has_local && !local_seed_subdir.empty()) {
    // Existing LOCAL wins in full. Do not even resolve an unused seed path;
    // normal Fresh Debug also never reads seed state.
    auto const local_seed_dir = ResolvePrivateDirectory(
        private_root, local_seed_subdir, "LOCAL seed");
    ae::RamDomainStorage seed;
    if (!LoadUserStorageFile(seed, local_seed_dir))
      FailProfilePath("LOCAL seed", local_seed_dir, "cannot load user.bin");
    SeedClientLocalStorage(local, seed);
  }
#endif
}
}  // namespace apptraverse::example::surfaces
