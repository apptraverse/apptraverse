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
  auto store = AppStore(options["--store"], "shared-editor");
  if (fs::exists(store / "catalog.bin")) {
    Bytes bytes; Catalog previous;
    if (!ReadFile(store / "catalog.bin", bytes) || !ReadCatalog(bytes, previous) ||
        through < previous.generation) return 3;
  }
  Catalog catalog{kCatalogFormat, through, {}, {}, {}, {}};
  std::vector<ae::RamDomainStorage> releases;
  auto record = [&](std::string id, fs::path path, Bytes bytes) {
    if (bytes.empty() || !Write(store / path, bytes)) return false;
    auto existing = FindComponent(catalog, id);
    if (!existing) catalog.components.push_back({std::move(id), bytes.size(), path.generic_string()});
    return true;
  };
  std::map<std::string, Bytes> executables;
  for (unsigned release = 0; release <= through; ++release) {
    auto graph = BuildEditorRelease(release, options["--assets"]);
    if (!graph.state.contains(kEditorReleaseId)) return 3;
    unsigned executable = release >= 2 ? 1 : 0;
    Release metadata{release, executable, "supply/" + std::to_string(release),
        {{"en", "", EditorLocaleId("en").id(), 0},
         {"ru", LanguageId(0, "ru"), EditorLocaleId("ru").id(), 0}}};
    if (release >= 1) metadata.languages.push_back({"de", LanguageId(1, "de"), EditorLocaleId("de").id(), 1});
    auto directory = fs::path{"images"} / ("R" + std::to_string(release));
    auto full = FullState(graph, release);
    if (!record(metadata.supply, directory / "supply.bin", full) ||
        !Write(store / directory / "release.bin", Encode(metadata)) ||
        !Write(store / directory / "application-id", Bytes{'s','h','a','r','e','d','-','e','d','i','t','o','r'})) return 3;
    for (auto const& resource : metadata.languages) {
      if (resource.full.empty() || FindComponent(catalog, resource.full)) continue;
      auto language = BuildEditorLocale(resource.locale);
      if (!record(resource.full, fs::path{"resources"} / (resource.locale + ".ats"),
                  FullState(language, resource.revision))) return 3;
    }
    catalog.compatible_executables[release] = {executable};
    for (auto platform : {"windows-x64", "linux-x64"}) {
      auto key = "--" + std::string{platform} + "-e" + std::to_string(executable);
      if (!options.contains(key)) continue;
      Bytes binary;
      if (!ReadFile(options[key], binary) || binary.empty()) return 3;
      auto id = ExeId(platform, executable);
      auto [found, inserted] = executables.try_emplace(id);
      if (inserted) found->second = PackageRaw(binary, 2, executable, executable);
      auto path = directory / platform;
      auto name = std::string{platform} == "windows-x64" ? "update_lab.exe" : "update_lab";
      if (!Write(store / path / name, binary) ||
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
        auto entry = store / path / "shared_editor_launcher";
        if (fs::exists(entry)) fs::permissions(entry, fs::perms::owner_exec, fs::perm_options::add, error);
        if (error) return 3;
      }
#endif
      catalog.platforms[platform].push_back(release);
    }
    catalog.releases.push_back(std::move(metadata));
    releases.push_back(std::move(graph));
  }
  for (unsigned from = 0; from <= through; ++from) for (unsigned to = 0; to <= through; ++to) {
    if (from + 1 != to && to + 1 != from) continue;
    auto path = fs::path{"images"} / ("R" + std::to_string(to)) / "deltas" /
        ("from-R" + std::to_string(from)) / "state.ats";
    if (!record(DeltaId(from, to), path, DeltaState(releases[from], releases[to], from, to))) return 3;
  }
  if (!AtomicWrite(store / "catalog.bin", Encode(catalog))) return 3;
  std::cout << "Published shared-editor R0..R" << through << " / E0..E" <<
      (through >= 2 ? 1 : 0) << ", " << catalog.components.size() << " components\n";
  return 0;
}
