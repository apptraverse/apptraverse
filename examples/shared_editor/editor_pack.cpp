#include "editor_update.h"
#include "../update_lab/state_package.h"
#include "../update_lab/install.h"
#include <algorithm>
#include <iostream>
#include <map>

using namespace update_lab;
using namespace apptraverse::example::shared_editor;
namespace {
bool Write(fs::path const& path, Bytes const& bytes) {
  if (fs::exists(path)) {
    Bytes previous;
    return ReadFile(path, previous) && previous == bytes;
  }
  return AtomicWrite(path, bytes);
}
}
int main(int argc, char** argv) {
  std::map<std::string, std::string> options;
  for (int i = 1; i < argc; ++i) {
    std::string key = argv[i];
    if (key == "--help") {
      std::cout << "shared_editor_pack --store ROOT --assets PATH [--through 0|1|2]\n"
          " [--windows-x64-e0 FILE --windows-x64-e1 FILE --windows-x64-launcher FILE]\n"
          " [--linux-x64-e0 FILE --linux-x64-e1 FILE --linux-x64-launcher FILE]\n"
          " [--registration-config OWNER_EXPORTED_JSON] [--push-uid ACTUAL_UID]\n"
          " [--windows-x64-e0-helper FILE --windows-x64-e1-helper FILE]\n"
          " [--linux-x64-e0-helper FILE --linux-x64-e1-helper FILE]\n"
          "Publishes isolated apps/app-shared-editor, native full/adjacent deltas,\n"
          "R0/E0 en+optionalru; R1/E0 addsde; R2/E1 new linked ImageControl/Image/icon.\n";
      return 0;
    }
    if (!key.starts_with("--") || i + 1 >= argc || !options.emplace(key, argv[++i]).second)
      return 2;
  }
  if (!options.contains("--store") || !options.contains("--assets")) return 2;
  unsigned through = 2;
  if (options.contains("--through")) {
    if (options["--through"].size() != 1 || options["--through"][0] < '0' || options["--through"][0] > '2') return 2;
    through = options["--through"][0] - '0';
  }
  std::string registration_parent;
  if (options.contains("--registration-config")) {
    Bytes bytes;
    if (!ReadFile(options["--registration-config"], bytes, 4096)) return 2;
    std::string config(bytes.begin(), bytes.end());
    constexpr std::string_view field = "\"parent_uid\":\"";
    auto at = config.find(field);
    if (config.find("\"application\":\"shared-editor\"") == config.npos || at == config.npos) return 2;
    at += field.size(); auto end = config.find('"', at);
    if (end == config.npos || end - at != 36) return 2;
    registration_parent = config.substr(at, end - at);
    for (std::size_t i = 0; i != registration_parent.size(); ++i) {
      auto c = registration_parent[i]; bool dash = i == 8 || i == 13 || i == 18 || i == 23;
      if (dash ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return 2;
    }
    if (registration_parent == "00000000-0000-0000-0000-000000000000") return 2;
  }
  if (options.contains("--push-uid")) {
    auto const& uid = options["--push-uid"];
    if (uid.size() != 36 || uid == "00000000-0000-0000-0000-000000000000") return 2;
    for (std::size_t i = 0; i != uid.size(); ++i) {
      auto c = uid[i]; bool dash = i == 8 || i == 13 || i == 18 || i == 23;
      if (dash ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return 2;
    }
  }
  for (auto platform : {"windows-x64", "linux-x64"}) for (unsigned e = 0; e <= 1; ++e) {
    auto key = "--" + std::string{platform} + "-e" + std::to_string(e);
    if (options.contains(key) && !options.contains(key + "-helper")) {
      std::cerr << "Each supplied executable requires its matching bitmap helper\n"; return 2;
    }
  }
  auto store = AppStore(options["--store"], "shared-editor");
  FileLock publication_lock{store / "publisher.lock"};
  if (!publication_lock.acquired()) {
    std::cerr << "Another publisher owns this application store\n";
    return 3;
  }
  Catalog previous{};
  if (fs::exists(store / "catalog.bin")) {
    Bytes bytes;
    if (!ReadFile(store / "catalog.bin", bytes) || !ReadCatalog(bytes, previous)) return 3;
  }
  Catalog catalog{kCatalogFormat, std::max(through, previous.generation), {}, {}, {}, {}};
  catalog.releases = previous.releases;
  catalog.components = previous.components;
  catalog.platforms = previous.platforms;
  catalog.compatible_executables = previous.compatible_executables;
  std::vector<ae::RamDomainStorage> releases;
  auto record = [&](std::string id, fs::path path, Bytes bytes) {
    auto existing = FindComponent(catalog, id);
    if (existing && (existing->size != bytes.size() || existing->path != path.generic_string())) return false;
    if (bytes.empty() || !Write(store / path, bytes)) return false;
    if (!existing) catalog.components.push_back({std::move(id), bytes.size(), path.generic_string()});
    return true;
  };
  std::map<std::string, Bytes> executables;
  for (unsigned release = 0; release <= through; ++release) {
    ae::RamDomainStorage graph;
    if (auto published = FindRelease(previous, release)) {
      auto component = FindComponent(previous, published->supply);
      Bytes bytes; unsigned revision{};
      if (!component || !ReadFile(store / component->path, bytes) ||
          !ApplyStatePackage(bytes, graph, revision) || revision != release) return 3;
    } else graph = BuildEditorRelease(release, options["--assets"], registration_parent, options.contains("--push-uid") ? options["--push-uid"] : std::string{});
    if (!graph.state.contains(kEditorReleaseId)) return 3;
    unsigned executable = release >= 2 ? 1 : 0;
    Release metadata{release, executable, "supply/" + std::to_string(release),
        {{"en", "", EditorLocaleId("en").id(), 0},
         {"ru", LanguageId(release >= 2 ? 2 : 0, "ru"), EditorLocaleId("ru").id(), release >= 2 ? 2U : 0U}}};
    if (release >= 1) metadata.languages.push_back({"de", LanguageId(1, "de"), EditorLocaleId("de").id(), 1});
    if (auto existing = FindRelease(previous, release); existing && Encode(*existing) != Encode(metadata)) {
      std::cerr << "Published release metadata differs; choose a new release/store\n";
      return 3;
    }
    auto directory = fs::path{"images"} / ("R" + std::to_string(release));
    auto full = FullState(graph, release);
    if (!record(metadata.supply, directory / "supply.bin", full) ||
        !Write(store / directory / "release.bin", Encode(metadata)) ||
        !Write(store / directory / "application-id", Bytes{'s','h','a','r','e','d','-','e','d','i','t','o','r'}) ||
        !Write(store / directory / "executable-name", Bytes{'s','h','a','r','e','d','_','e','d','i','t','o','r'})) return 3;
    for (auto const& resource : metadata.languages) {
      if (resource.full.empty() || FindComponent(catalog, resource.full)) continue;
      auto language = BuildEditorLocale(resource.locale, release);
      if (!record(resource.full, fs::path{"resources"} / (resource.locale + "-r" + std::to_string(resource.revision) + ".ats"),
                  FullState(language, resource.revision))) return 3;
    }
    auto& compatible = catalog.compatible_executables[release];
    if (std::find(compatible.begin(), compatible.end(), executable) == compatible.end()) compatible.push_back(executable);
    for (auto platform : {"windows-x64", "linux-x64"}) {
      auto key = "--" + std::string{platform} + "-e" + std::to_string(executable);
      if (!options.contains(key)) continue;
      Bytes binary, helper;
      if (!ReadFile(options[key], binary) || binary.empty() ||
          !ReadFile(options[key + "-helper"], helper) || helper.empty()) return 3;
      auto id = ExeId(platform, executable);
      auto [found, inserted] = executables.try_emplace(id);
      if (inserted) found->second = PackageRaw(Encode(ExecutableBundle{binary, helper}), 3, executable, executable);
      auto path = directory / platform;
      auto name = std::string{platform} == "windows-x64" ? "shared_editor.exe" : "shared_editor";
      auto helper_name = std::string{platform} == "windows-x64" ? "shared_editor_bitmap_cache.exe" : "shared_editor_bitmap_cache";
      if (!Write(store / path / name, binary) || !Write(store / path / helper_name, helper) ||
          !record(id, fs::path{"executables"} / platform / ("E" + std::to_string(executable) + ".ats"), found->second)) return 3;
      auto launcher = options.find("--" + std::string{platform} + "-launcher");
      if (launcher != options.end()) {
        Bytes bytes;
        if (!ReadFile(launcher->second, bytes) || !Write(store / path /
            (std::string{platform} == "windows-x64" ? "shared_editor_launcher.exe" : "shared_editor_launcher"), bytes)) return 3;
      }
#ifndef _WIN32
      if (std::string{platform} == "linux-x64") {
        std::error_code error;
        fs::permissions(store / path / name, fs::perms::owner_exec, fs::perm_options::add, error);
        if (error) return 3;
        fs::permissions(store / path / helper_name, fs::perms::owner_exec, fs::perm_options::add, error);
        if (error) return 3;
        auto entry = store / path / "shared_editor_launcher";
        if (fs::exists(entry)) fs::permissions(entry, fs::perms::owner_exec, fs::perm_options::add, error);
        if (error) return 3;
      }
#endif
      auto& supported = catalog.platforms[platform];
      if (std::find(supported.begin(), supported.end(), release) == supported.end()) supported.push_back(release);
    }
    if (!FindRelease(catalog, release)) catalog.releases.push_back(std::move(metadata));
    releases.push_back(std::move(graph));
  }
  for (unsigned from = 0; from <= through; ++from) for (unsigned to = 0; to <= through; ++to) {
    if (from + 1 != to && to + 1 != from) continue;
    auto path = fs::path{"images"} / ("R" + std::to_string(to)) / "deltas" /
        ("from-R" + std::to_string(from)) / "state.ats";
    if (!record(DeltaId(from, to), path, DeltaState(releases[from], releases[to], from, to))) return 3;
    auto target = FindRelease(catalog, to); auto origin = FindRelease(catalog, from);
    if (!target || !origin) return 3;
    for (auto const& resource : target->languages) {
      auto old = FindLanguage(*origin, resource.locale);
      if (!old || old->full.empty() || resource.full.empty() || old->revision == resource.revision) continue;
      auto before = BuildEditorLocale(resource.locale, from);
      auto after = BuildEditorLocale(resource.locale, to);
      auto relative = fs::path{"images"} / ("R" + std::to_string(to)) / "deltas" /
          ("from-R" + std::to_string(from)) / (resource.locale + ".ats");
      if (!record(DeltaId(old->revision, resource.revision, resource.locale), relative,
                  DeltaState(before, after, old->revision, resource.revision))) return 3;
    }
  }
  if (!AtomicWrite(store / "catalog.bin", Encode(catalog))) return 3;
  std::cout << "Published shared-editor R0..R" << through << " / E0..E" <<
      (through >= 2 ? 1 : 0) << ", " << catalog.components.size() << " components\n";
  return 0;
}
