#include "publish.h"
#include "model.h"
#include "install.h"
#include "apptraverse/directory_domain_storage.h"
#include <algorithm>
#include <iostream>

namespace update_lab {
Bytes ReadInput(fs::path const& p) { Bytes b; if (!ReadFile(p, b)) Fail("cannot read " + p.string()); return b; }
void WriteOutput(fs::path const& p, Bytes const& b) { if (b.empty() || !AtomicWrite(p, b)) Fail("cannot write " + p.string()); }
namespace {
void Layers(fs::path const& dir, ae::RamDomainStorage const& state) {
  apptraverse::DirectoryDomainStorage disk{dir};
  for (auto const& [id, classes] : state.state) {
    auto object = dir / std::to_string(id.id());
    fs::create_directories(object);
    if (!classes) {
      if (!AtomicWrite(object / ".removed", {})) Fail("cannot write tombstone");
      continue;
    }
    for (auto const& [cls, versions] : *classes) {
      fs::create_directories(object / std::to_string(cls));
      for (auto const& [v, bytes] : versions)
        if (!AtomicWrite(apptraverse::DirectoryDomainStorageLayerPath(dir, {id, cls, v}), bytes))
          Fail("cannot write layer");
    }
  }
  for (auto const& [id, scope] : state.object_scopes)
    if (!disk.CommitObjectScope(id, scope, true)) Fail("cannot write object scope");
}
void DeltaLayers(fs::path const& dir, Bytes const& bytes) {
  StatePackage package; StateDelta delta; Bytes raw;
  ae::RamDomainStorage changed;
  if (!UnpackRaw(bytes, package, raw) || !Decode(raw, delta) ||
      !apptraverse::DeserializeNativeStorage(changed, delta.scope_metadata)) Fail("delta unpack failed");
  changed.state = std::move(delta.changed);
  Layers(dir, changed);
  // Scope replacement and removals also describe transitions with no changed layer.
  delta.changed.clear();
  WriteOutput(dir / "operations.bin", Encode(delta));
}

}
int PublishStore(int argc, char** argv) {
  RegisterModel();
  std::map<std::string, std::string> options;
  if ((argc - 2) % 2 != 0) Fail("publish options require a value");
  for (int i = 2; i < argc; i += 2) options[argv[i]] = argv[i+1];
  if (!options.contains("--out")) Fail("publish requires --out");
  std::string app;
  if (auto name = options.find("--app"); name != options.end()) {
    if (!ValidAppId(name->second)) Fail("invalid application ID");
    app = name->second;
  }
  auto store = AppStore(options.at("--out"), app);
  bool install_files = false;
  for (auto const& [key, value] : options) if (key.ends_with("-bitmap-cache")) install_files = true;
  if (install_files && app.empty()) Fail("bitmap-cache images require --app");
  auto preset_option = options.find("--device-presets");
  bool device_presets = preset_option != options.end();
  if (device_presets && (preset_option->second != "true" || !install_files))
    Fail("--device-presets true requires a named bitmap-cache application");
  FileLock lock{store / "publisher.lock"};
  if (!lock.acquired()) Fail("publisher already running");
  Catalog catalog{kCatalogFormat, 0, {}, {}, {}, {}};
  Catalog published{};
  if (fs::exists(store / "catalog.bin")) {
    if (!ReadCatalog(ReadInput(store / "catalog.bin"), published)) Fail("incompatible store; choose a new output directory");
    for (auto const& release : published.releases)
      if (release.supply.starts_with("supply-cache/") != install_files)
        Fail("published application uses a different placement policy; choose a new application ID");
    if (!published.releases.empty() && published.textures.empty() == device_presets)
      Fail("published application uses a different device preset policy; choose a new application ID");
    catalog.components = published.components;
    catalog.platforms = published.platforms;
  }
  auto immutable = [&](fs::path const& path, Bytes const& bytes) {
    if (!fs::exists(path)) { WriteOutput(path, bytes); return; }
    if (ReadInput(path) != bytes) Fail("published artifact differs: " + path.string() + "; use a new release or store");
  };
  auto record = [&](std::string const& id, fs::path const& path, Bytes const& bytes) {
    immutable(store / path, bytes);
    if (!FindComponent(catalog, id)) catalog.components.push_back({id, bytes.size(), path.generic_string()});
  };
  unsigned through = options.contains("--through") ? std::stoul(options.at("--through")) : 3;
  if (through > 3) Fail("fixture supplies R0 through R3");
  if (!published.releases.empty() && through < published.generation) Fail("cannot remove published releases");
  std::vector<DistilledRelease> releases;
  struct BuiltTexture {
    TextureSelection selection;
    ae::RamDomainStorage graph;
  };
  std::map<std::string, BuiltTexture> previous_textures;
  // This prototype permits only an invariant compiled subset across its compatible
  // E0/E1 and data-only releases. This is exactly the input used by `pack seed`.
  ae::RamDomainStorage compiled;
  if (install_files) compiled = DistillRelease(0, "native-bootstrap", true).embedded;
  // A single E may appear in multiple complete release images.
  std::map<std::string, Bytes> encoded_executables;
  for (unsigned n = 0; n <= through; ++n) {
    auto dir = fs::path{"images"} / ("R" + std::to_string(n));
    auto current = DistillRelease(n, app, install_files);
    if (install_files && (current.embedded.state != compiled.state ||
        current.embedded.object_scopes != compiled.object_scopes))
      Fail("Embedded placement differs from the invariant compiled seed; rebuild with a compatible placement policy");
    if (device_presets) {
      auto variants = BuildTexturePresets(n, current.install_file);
      if (variants.empty()) Fail("cannot build texture presets");
      auto& selections = catalog.textures[n];
      std::map<std::string, BuiltTexture> built;
      for (auto& variant : variants) {
        auto& selection = variant.selection;
        if (!ValidAppId(selection.preset) || !selection.resolution || selection.target_resolution ||
            std::any_of(selections.begin(), selections.end(), [&](auto const& previous) {
              return previous.preset == selection.preset;
            }))
          Fail("invalid or duplicate texture preset " + selection.preset);
        ae::RamDomainStorage graph;
        unsigned revision{};
        if (!ApplyStatePackage(variant.package, graph, revision) || revision != selection.revision)
          Fail("invalid native texture preset " + selection.preset);
        selection.component = TextureId(n, selection.preset);
        auto previous = previous_textures.find(selection.preset);
        if (previous != previous_textures.end()) {
          auto const& old = previous->second;
          auto compatible = selection.format == old.selection.format &&
              selection.resolution == old.selection.resolution && selection.recipe == old.selection.recipe;
          if (compatible && selection.revision == old.selection.revision &&
              graph.state == old.graph.state && graph.object_scopes == old.graph.object_scopes) {
            selection.component = old.selection.component;
          } else if (compatible && selection.revision > old.selection.revision) {
            auto delta = DeltaState(old.graph, graph, old.selection.revision, selection.revision);
            auto path = dir / "deltas" / ("from-R" + std::to_string(n - 1)) / "presets" /
                        selection.preset / "texture.ats";
            record(TextureDeltaId(n - 1, n, selection.preset), path, delta);
          }
        }
        record(selection.component, dir / "presets" / selection.preset / "texture.ats", variant.package);
        selections.push_back(selection);
        built.emplace(selection.preset, BuiltTexture{selection, std::move(graph)});
      }
      immutable(store / dir / "presets.bin", Encode(selections));
      previous_textures = std::move(built);
    }
    // Named demo releases have one compatible object schema across E0 and E1.
    if (!app.empty()) catalog.compatible_executables[n] = {0, 1};
    auto& r = current.definition;
    auto previous = releases.empty() ? nullptr : &releases.back();
    auto const& base = install_files ? current.install_file : current.embedded;
    record(r.supply, dir / (install_files ? "supply.bin" : "full.ats"), FullState(base, n));
    Layers(store / dir / "full", base);
    if (install_files) immutable(store / dir / "placement.bin", Encode(current.placement));
    for (auto& lang : r.languages) {
      if (lang.full.empty()) continue;
      auto const& graph = current.downloads.at(lang.locale);
      auto old = previous ? FindLanguage(previous->definition, lang.locale) : nullptr;
      if (old && !old->full.empty()) {
        auto const& before = previous->downloads.at(lang.locale);
        if (before.state == graph.state && before.object_scopes == graph.object_scopes) {
          lang.revision = old->revision; lang.full = old->full;
        }
      }
      record(lang.full, dir / "downloads" / (lang.locale + ".ats"), FullState(graph, lang.revision));
    }
    for (auto platform : {"windows-x64", "linux-x64"}) {
      auto key = "--" + std::string{platform} + "-e" + std::to_string(r.executable);
      if (!options.contains(key)) continue;
      auto& supported = catalog.platforms[platform];
      if (std::find(supported.begin(), supported.end(), n) == supported.end()) supported.push_back(n);
      auto exe = ReadInput(options.at(key));
      auto elf = std::string{platform} == "linux-x64";
      auto path = store / dir / platform / (elf ? "update_lab" : "update_lab.exe");
      immutable(path, exe);
      Bytes helper;
      auto helper_option = options.find(key + "-bitmap-cache");
      if (install_files && helper_option == options.end()) Fail("bitmap-cache image requires " + key + "-bitmap-cache");
      if (helper_option != options.end()) {
        helper = ReadInput(helper_option->second);
        auto helper_path = path.parent_path() / (elf ? "update_lab_bitmap_cache" : "update_lab_bitmap_cache.exe");
        immutable(helper_path, helper);
#ifndef _WIN32
        if (elf) fs::permissions(helper_path, fs::perms::owner_exec, fs::perm_options::add);
#endif
      }
#ifndef _WIN32
      if (elf) fs::permissions(path, fs::perms::owner_exec, fs::perm_options::add);
#endif
      auto id = ExeId(platform, r.executable);
      auto [packed, inserted] = encoded_executables.try_emplace(id);
      if (inserted) packed->second = helper.empty() ? PackageRaw(exe, 2, r.executable, r.executable) :
          PackageRaw(Encode(ExecutableBundle{exe, helper}), 3, r.executable, r.executable);
      record(id, dir / platform / "update.ats", packed->second);
      auto launcher = options.find("--" + std::string{platform} + "-launcher");
      if (launcher != options.end()) {
        auto entry = path.parent_path() / (elf ? "update_lab_launcher" : "update_lab_launcher.exe");
        immutable(entry, ReadInput(launcher->second));
#ifndef _WIN32
        if (elf) fs::permissions(entry, fs::perms::owner_exec, fs::perm_options::add);
#endif
      }
      // Accept matching producer artifacts, including telemetry decoder dictionaries and symbols.
      for (auto suffix : {"-telemetry", "-symbols"}) {
        if (!options.contains(key + suffix)) continue;
        fs::path source = options.at(key + suffix);
        auto dest = store / dir / platform / "telemetry";
        fs::create_directories(dest);
        fs::copy(source, dest / source.filename(), fs::copy_options::recursive | fs::copy_options::overwrite_existing);
      }
    }
    immutable(store / dir / "release.bin", Encode(r));
    if (!app.empty()) immutable(store / dir / "application-id", Bytes{app.begin(), app.end()});
    catalog.releases.push_back(r);
    releases.push_back(std::move(current));
  }
  for (std::size_t i = 1; i < releases.size(); ++i) {
    auto const& src = releases[i - 1];
    auto const& dst = releases[i];
    auto from = src.definition.id, to = dst.definition.id;
    auto dir = fs::path{"images"} / ("R" + std::to_string(to)) / "deltas" / ("from-R" + std::to_string(from));
    auto base = DeltaState(install_files ? src.install_file : src.embedded,
                           install_files ? dst.install_file : dst.embedded, from, to);
    record(DeltaId(from, to), dir / "state.ats", base);
    DeltaLayers(store / dir / "state", base);
    for (auto const& lang : dst.definition.languages) {
      auto old = FindLanguage(src.definition, lang.locale);
      if (!old || old->full.empty() || lang.full.empty() || lang.revision == old->revision) continue;
      if (lang.revision < old->revision) Fail("downloaded resource revision must move forward");
      auto delta = DeltaState(src.downloads.at(lang.locale), dst.downloads.at(lang.locale), old->revision, lang.revision);
      record(DeltaId(old->revision, lang.revision, lang.locale), dir / "downloads" / (lang.locale + ".ats"), delta);
    }
  }
  for (auto platform : {"windows-x64", "linux-x64"}) {
    auto key = "--" + std::string{platform} + "-e2";
    if (options.contains(key)) record(ExeId(platform, 2), fs::path{"fixtures"} / platform / "broken.ats",
                                    PackageRaw(ReadInput(options.at(key)), 2, 2, 2));
  }
  catalog.generation = through;
  WriteOutput(store / "catalog.bin", Encode(catalog));
  std::cout << "Published " << releases.size() << " releases, " << catalog.components.size() << " components" << (app.empty() ? "" : " for " + app) << "\n";
  return 0;
}
}
