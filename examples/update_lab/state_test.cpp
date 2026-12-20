#include "model.h"
#include "install.h"
#include "apptraverse/distill.h"
#include "apptraverse/overlay_domain_storage.h"
#include <iostream>
#include <chrono>
using namespace update_lab;
struct LegacyIntent {
  std::uint32_t release;
  std::string language;
  bool broken;
  AE_REFLECT_MEMBERS(release, language, broken)
};
void Require(bool value, char const* message) { if(!value)Fail(message); }
int main() {
  RegisterModel();
  {
    auto directory = fs::temp_directory_path() / "apptraverse-update-lab-install-test" /
        std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    Bytes old_app{1, 2}, new_app{3, 4}, new_helper{5, 6}, actual;
    auto old_package = PackageRaw(old_app, 2, 1, 1);
    auto new_package = PackageRaw(Encode(ExecutableBundle{new_app, new_helper}), 3, 1, 1);
    Require(InstallExecutableFiles(directory, old_package, 1) && InstallExecutableFiles(directory, new_package, 1) &&
            ReadFile(directory / BinaryName(), actual) && actual == new_app &&
            ReadFile(directory / BitmapHelperName(), actual) && actual == new_helper,
            "inactive same-E local files are atomically replaced by a complete application/helper pair");
    Require(!InstallExecutableFiles(ExecutableDirectory(), new_package, 1), "the executing directory cannot be replaced");
#ifndef _WIN32
    std::error_code ec;
    for (auto const& file : {directory / BinaryName(), directory / BitmapHelperName()}) {
      fs::permissions(file, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, ec);
      Require(!ec, "clear interrupted candidate execute permission");
    }
    Require(InstallExecutableFiles(directory, new_package, 1), "identical inactive files finish interrupted chmod");
    for (auto const& file : {directory / BinaryName(), directory / BitmapHelperName()})
      Require((fs::status(file).permissions() & fs::perms::owner_exec) != fs::perms::none,
              "both inactive files recover executable permission");
#endif
  }
  Require(Encode(Intent{4, "ru", InstallMode::Preferred}) == Encode(LegacyIntent{4, "ru", false}) &&
          Encode(Intent{4, "ru", InstallMode::BrokenFixture}) == Encode(LegacyIntent{4, "ru", true}),
          "existing persisted DownloadNode intents keep their wire representation");
  Frame frame{kDeliveryProtocol,Chunk,"language/2/de",17,Bytes(10000,42)};frame.request=123;
  auto encoded=Encode(frame);std::vector<FramePiece> pieces;
  for(std::size_t n=0;n<encoded.size();n+=512)
    pieces.push_back({123,static_cast<std::uint32_t>(encoded.size()),static_cast<std::uint32_t>(n),
        Bytes{encoded.begin()+n,encoded.begin()+std::min(n+512,encoded.size())}});
  FrameAssembler assembler;std::optional<Frame> result;
  for(auto it=pieces.rbegin();it!=pieces.rend();++it) {
    result=assembler.Receive(*it);
    if(it+1!=pieces.rend()) Require(!assembler.Receive(*it),"duplicate piece must not complete a partial frame");
  }
  Require(result && result->payload==frame.payload && result->chunk==17,"unordered native transport pieces reassemble exactly");
  Require(!assembler.Receive({1, 10, 9, Bytes{1, 2}}) && assembler.buffered() == 0,
          "out of range block discarded");
  FrameAssembler overlapping;
  Require(!overlapping.Receive({123,static_cast<std::uint32_t>(encoded.size()),0,Bytes{encoded.begin(),encoded.begin()+512}}),"partial transport frame");
  Require(!overlapping.Receive({123,static_cast<std::uint32_t>(encoded.size()),256,Bytes{encoded.begin()+256,encoded.begin()+768}}),"overlapping retransmission remains partial");
  auto recovered=overlapping.Receive({123,static_cast<std::uint32_t>(encoded.size()),700,Bytes{encoded.begin()+700,encoded.end()}});
  Require(recovered&&recovered->payload==frame.payload,"overlapping retransmission with changed fragment sizes");
  {
    Catalog catalog{kCatalogFormat, 5, {}, {}, {{"test", {4, 5}}, {"older", {4}}}, {}};
    catalog.releases = {{4, 1, "supply/4", {{"ru", "language/4/ru", 22, 4}}},
                        {5, 3, "supply/5", {{"ru", "", 22, 5}}}};
    catalog.components = {{DeltaId(4, 5), 100, ""}, {ExeId("test", 3), 5000, ""}, {"supply/5", 300, ""}};
    ResolveRequest query{"test", 4, 1, {kLatest, "ru"}, {{"ru", 4}}, {{DeltaId(4, 5), 64}}};
    UpdatePlan plan{};
    Require(Resolve(catalog, query, plan).empty() && plan.bytes == 5100 && plan.remaining == 5036
            && plan.executable == 3 && plan.resources.empty() && plan.image.resources.empty(),
            "future release, partial byte credit, installed locale now embedded");
    query.target.mode = InstallMode::DataOnly;
    Require(!Resolve(catalog, query, plan).empty(), "data-only requires explicit executable compatibility");
    catalog.compatible_executables[5] = {1};
    Require(Resolve(catalog, query, plan).empty() && plan.bytes == 100 && plan.remaining == 36 &&
            plan.executable == 1 && plan.image.release.executable == 1 && plan.executable_id.empty(),
            "data-only targets the same release, preserving the running executable");
    query.target.mode = InstallMode::Preferred;
    query.current = kLatest; query.executable = 3;
    Require(Resolve(catalog, query, plan).empty() && plan.bytes == 300 && plan.supply.steps == std::vector<std::string>{"supply/5"},
            "clean install resolves one full state");
    query.current = 4; query.platform = "older"; query.executable = 1;
    Require(Resolve(catalog, query, plan).empty() && plan.intent.release == 4 && plan.bytes == 0,
            "latest is scoped to the platform");
    query.platform = "test";
    catalog.components.erase(catalog.components.begin());
    Require(Resolve(catalog, query, plan).find(DeltaId(4,5)) != std::string::npos && plan.intent.release == 4,
            "missing adjacent edge fails without a full fallback or partial result");
  }
  {
    Catalog catalog{kCatalogFormat, 8, {}, {}, {{"test", {4, 5}}}, {}, {}};
    catalog.releases = {{4, 0, "supply/4", {{"en", "", 1, 4}}},
                        {5, 0, "supply/5", {{"en", "", 1, 5}}}};
    catalog.textures[5] = {
        {"full-source", TextureId(5, "full-source"), 70, 240, TextureFormat::Jpeg, 1},
        {"compact-source", TextureId(5, "compact-source"), 70, 96, TextureFormat::Jpeg, 1},
        {"ready-bc1", TextureId(5, "ready-bc1"), 70, 96, TextureFormat::Bc1Srgb, 3}};
    catalog.components = {{DeltaId(4, 5), 10, ""},
                          {DeltaId(5, 4), 11, ""},
                          {catalog.textures[5][0].component, 100, ""},
                          {catalog.textures[5][1].component, 80, ""},
                          {catalog.textures[5][2].component, 60, ""}};
    ResolveRequest query{"test", 4, 0, {5, "en"}, {}, {{TextureId(5, "ready-bc1"), 20}}};
    query.device = {{TextureFormat::Jpeg, TextureFormat::Bc1Srgb}, 8192, true, TextureQuality::High};
    UpdatePlan plan{};
    Require(Resolve(catalog, query, plan).empty() && plan.catalog_generation == 8 && plan.image.texture &&
            plan.image.texture->preset == "ready-bc1" && plan.image.texture->target_resolution == 96 &&
            plan.image.texture->target_format == TextureFormat::Bc1Srgb &&
            plan.texture && plan.texture->steps == std::vector<std::string>{TextureId(5, "ready-bc1")} &&
            plan.remaining == 50 && plan.executable_id.empty(),
            "forward update selects compatible prepared preset with exact byte credit");
    catalog.textures[4] = {{"ready-bc1", TextureId(4, "ready-bc1"), 69, 96, TextureFormat::Bc1Srgb, 3}};
    catalog.components.push_back({TextureDeltaId(4, 5, "ready-bc1"), 17, ""});
    query.installed_texture = TextureId(4, "ready-bc1");
    Require(Resolve(catalog, query, plan).empty() && plan.texture && plan.texture->base == query.installed_texture &&
            plan.texture->steps == std::vector<std::string>{TextureDeltaId(4, 5, "ready-bc1")} &&
            plan.remaining == 27, "installed same-preset resource advances using its adjacent native delta");
    query.current = 5;
    query.installed_texture = TextureId(5, "ready-bc1");
    query.device = {{TextureFormat::Jpeg}, 8192, false, TextureQuality::Low};
    Require(Resolve(catalog, query, plan).empty() && plan.image.texture &&
            plan.image.texture->preset == "compact-source" && plan.bytes == 80 && plan.supply.steps.empty(),
            "same release can replace only the incompatible texture component");
    query.device.quality = TextureQuality::Medium;
    query.installed_texture = TextureId(5, "full-source");
    Require(Resolve(catalog, query, plan).empty() && plan.image.texture &&
            plan.image.texture->preset == "full-source" && plan.image.texture->target_resolution == 160 &&
            plan.image.texture->target_format == TextureFormat::Rgba8Srgb &&
            plan.texture && plan.texture->steps.empty() && plan.bytes == 0,
            "quality changes inside an installed source need only local conversion");
    query.preset = "ready-bc1";
    Require(!Resolve(catalog, query, plan).empty(), "pinned unsupported format rejected");
    query.preset.clear();
    query.target.release = 4;
    query.has_current_supply = false;
    Require(Resolve(catalog, query, plan).find("retained local installation") != std::string::npos &&
            plan.intent.release == 5, "missing active supply never permits a network downgrade");
    Catalog reopened{};
    Require(ReadCatalog(Encode(catalog), reopened) && !FindComponent(reopened, DeltaId(5, 4)) &&
            FindComponent(reopened, DeltaId(4, 5)), "backward components are excluded from serving");
    Require(ValidTextureComponent(TextureId(5, "full-source"), "full-source") &&
            !ValidTextureComponent("texture/../full-source", "full-source") &&
            !ValidTextureComponent("texture/05/full-source", "full-source"),
            "texture component IDs name an exact safe publication");
    InstalledImage installed{};
    Require(DecodeInstalledImage(EncodeInstalledImage(plan.image), installed) &&
            installed.texture && installed.texture->target_resolution == 160,
            "installed descriptor retains selected preset and effective resolution");
    installed.texture.reset();
    Require(DecodeInstalledImage(EncodeInstalledImage(installed), installed) && !installed.texture,
            "unprofiled installed descriptor stays compatible with previous format");
    ResolveRequest decoded{};
    Require(DecodeResolveRequest(EncodeResolveRequest(query, kDeliveryProtocol), decoded, kDeliveryProtocol) &&
            decoded.current == 5 && !decoded.has_current_supply && decoded.device.quality == TextureQuality::Medium,
            "device request wire roundtrip preserves active release and quality");
    Require(DecodeResolveRequest(EncodeResolveRequest(query, kLegacyDeliveryProtocol), decoded, kLegacyDeliveryProtocol) &&
            decoded.current == kLatest && decoded.device.formats.empty(),
            "legacy wire roundtrip still reads unprofiled request");
    UpdatePlan decoded_plan{};
    Require(DecodeUpdatePlan(EncodeUpdatePlan(plan, kDeliveryProtocol), decoded_plan) && decoded_plan.image.texture &&
            decoded_plan.texture && decoded_plan.texture->target == TextureId(5, "full-source"),
            "pinned update plan retains the exact selection after a restart");
    plan.image.texture.reset();
    plan.texture.reset();
    Require(DecodeUpdatePlan(EncodeUpdatePlan(plan, kLegacyDeliveryProtocol), decoded_plan) &&
            !decoded_plan.image.texture && !decoded_plan.texture && decoded_plan.intent.release == 5,
            "legacy update plan remains readable");
  }
  auto r0=BuildCompleteSupply(0);auto r1=BuildCompleteSupply(1);auto r2=BuildCompleteSupply(2);auto r3=BuildCompleteSupply(3);
  {
    StatePackage package;auto bytes=FullState(r0,0);
    Require(Decode(bytes,package)&&package.kind==0&&package.to==0,"package starts with typed metadata without file signature");
    Require(bytes.size()==24+package.compressed.size(),"package metadata has no magic string");
    Bytes raw;
    Require(UnpackRaw(bytes, package, raw) && !raw.empty(), "LZMA1 full state decodes");
    for (Bytes const& sample : {Bytes{}, Bytes{42}, Bytes(8192, 0xff)}) {
      auto packed = PackageRaw(sample, 2, 0, 0);
      Require(UnpackRaw(packed, package, raw) && raw == sample, "raw LZMA1 boundary round trip");
      package.compressed.pop_back();
      Require(!UnpackRaw(Encode(package), package, raw), "unfinished LZMA1 stream rejected");
    }
  }
  {
    auto d0 = DistillRelease(0), d1 = DistillRelease(1), d2 = DistillRelease(2);
    LanguagePack original, changed, german;
    auto en = FindLanguage(d0.definition, "en");
    auto de = FindLanguage(d2.definition, "de");
    Require(en && de && ReadLanguage(d0.embedded, *en, original) && ReadLanguage(d1.embedded, *en, changed)
            && original.text[Greeting] != changed.text[Greeting], "embedded translation changed");
    Require(!d2.embedded.state.contains(ae::ObjId{de->root}) &&
            ReadLanguage(d2.downloads.at("de"), *de, german), "optional root and its strings belong to one download");
  }
  {
    auto app = DistillRelease(3, "sample-app");
    auto english = FindLanguage(app.definition, "en"), russian = FindLanguage(app.definition, "ru");
    LanguagePack pack;
    Require(app.definition.languages.size() == 2 && english && english->full.empty() &&
            russian && !russian->full.empty() && app.downloads.size() == 1,
            "named demo ships only English and downloads Russian");
    Require(app.definition.supply == "supply/3" && app.install_file.state.empty() &&
            !app.embedded.state.contains(kBootstrapId) && !app.embedded.state.contains(kImageControlId),
            "legacy named graph and component IDs remain unchanged without placement opt-in");
    Require(ReadLanguage(app.embedded, *english, pack) && pack.text.size() == LifecycleTextCount &&
            pack.text[Title].find("sample-app") != std::string::npos &&
            !app.embedded.state.contains(ae::ObjId{russian->root}) &&
            !app.embedded.state.at(kPrefabId)->at(TextObject::kClassId).contains(1),
            "named app localization is namespaced and portable across E0 and E1");
  }
  {
    auto before = DistillRelease(0, "placement-test", true);
    auto r1 = DistillRelease(1, "placement-test", true);
    auto r2 = DistillRelease(2, "placement-test", true);
    auto r3 = DistillRelease(3, "placement-test", true);
    auto compiled = DistillRelease(0, "native-bootstrap", true);
    auto english = FindLanguage(before.definition, "en"), russian = FindLanguage(before.definition, "ru");
    LanguagePack pack;
    Require(before.definition.supply == "supply-cache/0" && before.embedded.state.size() == 1 &&
            before.embedded.state.contains(kBootstrapId) && before.embedded.state == r3.embedded.state &&
            before.embedded.object_scopes == r3.embedded.object_scopes &&
            before.embedded.state == compiled.embedded.state &&
            before.embedded.object_scopes == compiled.embedded.object_scopes,
            "named placement compiles only an invariant bootstrap with distinct supply IDs");
    Require(english && russian && ReadLanguage(before.install_file, *english, pack) &&
            !before.install_file.state.contains(ae::ObjId{russian->root}) &&
            before.downloads.at("ru").state.contains(kLocalizedImageControlId),
            "installed English and optional Russian ownership are disjoint");
    auto complete = BuildCompleteSupply(0, "placement-test", true);
    ae::RamDomainStorage merged;
    auto merge = [&](ae::RamDomainStorage const& source) {
      for (auto const& [id, layers] : source.state)
        Require(merged.state.emplace(id, layers).second, "every object belongs to exactly one partition");
      for (auto const& [id, scope] : source.object_scopes) merged.object_scopes.emplace(id, scope);
    };
    merge(before.embedded); merge(before.install_file);
    for (auto const& [name, download] : before.downloads) merge(download);
    Require(merged.state == complete.state && merged.object_scopes == complete.object_scopes,
            "partition union reproduces the complete native graph");
    PlacementManifest manifest;
    Require(RootDeclaration{kImageControlId}.placement == RootPlacement::InstallFile &&
            Decode(Encode(before.placement), manifest) && manifest.roots.size() == 6,
            "placement declarations persist independently of native objects");
    for (auto const& root : manifest.roots) {
      auto const& partition = root.placement == RootPlacement::Embedded ? before.embedded :
          root.placement == RootPlacement::InstallFile ? before.install_file : before.downloads.at(root.download);
      Require(partition.state.contains(root.root), "declared ownership root selects its partition");
      Require(root.root != kLocalizedImageControlId, "optional child is not a separate download root");
    }
    ImageData initial, same, revised, optional, optional_same, optional_revised;
    Require(ReadImage(before.install_file, kImageControlId, initial) &&
            ReadImage(r1.install_file, kImageControlId, same) &&
            ReadImage(r2.install_file, kImageControlId, revised) &&
            initial.id == same.id && same.id == revised.id && initial.revision == same.revision &&
            initial.jpeg == same.jpeg && revised.revision == initial.revision + 1 && revised.jpeg != initial.jpeg,
            "direct ImageControl link keeps identity and advances installed artwork only at R2");
    Require(ReadImage(before.downloads.at("ru"), kLocalizedImageControlId, optional) &&
            ReadImage(r2.downloads.at("ru"), kLocalizedImageControlId, optional_same) &&
            ReadImage(r3.downloads.at("ru"), kLocalizedImageControlId, optional_revised) &&
            optional.id == optional_same.id && optional.id == optional_revised.id &&
            optional.jpeg == optional_same.jpeg && optional.revision == optional_same.revision &&
            optional_revised.revision == optional.revision + 1 && optional_revised.jpeg != optional.jpeg,
            "optional localized Image revision changes only at R3 inside Russian download");
    Require(initial.jpeg.size() > 2 && initial.jpeg[0] == 0xff && initial.jpeg[1] == 0xd8,
            "canonical image stores encoded JPEG bytes");
    unsigned revision = 0;
    Require(ApplyStatePackage(DeltaState(before.install_file, r1.install_file, 0, 1), before.install_file, revision) &&
            ApplyStatePackage(DeltaState(before.install_file, r2.install_file, 1, 2), before.install_file, revision) &&
            before.install_file.state == r2.install_file.state,
            "install-file adjacent deltas carry native image revisions exactly");
  }
  ae::RamDomainStorage state;unsigned version=0;
  Require(ApplyStatePackage(FullState(r0,0),state,version),"full load");
  for(unsigned r=1;r<4;++r) {
    auto target=BuildCompleteSupply(r);
    Require(ApplyStatePackage(DeltaState(state,target,r-1,r),state,version),"delta apply");
    Bytes actual,expected;apptraverse::SerializeUserStorage(state,actual);apptraverse::SerializeUserStorage(target,expected);
    Require(actual==expected,"delta must reproduce complete native image");
  }
  Require(!ApplyStatePackage(DeltaState(r0,r1,0,1),state,version),"wrong base version rejected");
  auto deleted=BuildSupply(3);
  deleted.state.erase(kSupplyId);deleted.object_scopes.erase(kSupplyId);
  deleted.state[ae::ObjId{123}]=std::nullopt;
  deleted.state[kPrefabId]->at(TextObject::kClassId).erase(1);
  Require(ApplyStatePackage(DeltaState(state,deleted,3,4),state,version),"delta deletion apply");
  Bytes exact,expected;apptraverse::SerializeUserStorage(state,exact);apptraverse::SerializeUserStorage(deleted,expected);
  Require(exact==expected,"layer removal, object removal, tombstone and scopes preserved");
  ae::RamDomainStorage empty_before,empty_after;
  empty_before.state[ae::ObjId{1}]=std::nullopt;
  empty_before.state[ae::ObjId{2}].emplace();(*empty_before.state[ae::ObjId{2}])[123];
  (*empty_before.state[ae::ObjId{2}])[456][0]=Bytes{1};
  empty_after.state[ae::ObjId{1}].emplace();empty_after.state[ae::ObjId{2}].emplace();
  (*empty_after.state[ae::ObjId{2}])[456];(*empty_after.state[ae::ObjId{2}])[789];
  empty_after.state[ae::ObjId{3}].emplace();
  unsigned empty_version=0;
  Require(ApplyStatePackage(DeltaState(empty_before,empty_after,0,1),empty_before,empty_version),"empty native map delta apply");
  apptraverse::SerializeUserStorage(empty_before,exact);apptraverse::SerializeUserStorage(empty_after,expected);
  Require(exact==expected,"empty objects/classes and tombstone replacement preserved");
  auto runtime_prefabs = BuildRuntimePrefabs();
  r0.state.insert(runtime_prefabs.state.begin(), runtime_prefabs.state.end());
  r0.object_scopes.insert(runtime_prefabs.object_scopes.begin(), runtime_prefabs.object_scopes.end());
  ae::RamDomainStorage user;
  apptraverse::OverlayDomainStorage overlay{user, r0, {kPrefabId, kSupplyId}};
  ae::Domain domain{overlay};
  auto prefabs = apptraverse::LoadApplication<PrefabCatalog>(domain, kPrefabCatalogId);
  Require(prefabs->text.is_valid() && !prefabs->text.is_loaded() &&
          prefabs->user_changed.is_valid() && !prefabs->user_changed.is_loaded() &&
          prefabs->local_changed.is_valid() && !prefabs->local_changed.is_loaded() &&
          prefabs->download_changed.is_valid() && !prefabs->download_changed.is_loaded(),
          "distilled prefab catalog retains lazy typed links");
  auto clone = ClonePrefab(domain, prefabs->text);
  auto clone_id = clone.id();
  clone->name = "custom";
  clone.Save();
  Require(!clone->badge_available && !clone->owns_badge && clone->origin_id() == prefabs->text.id(),
          "S0 clone has stable origin and no invented S1 layer");

  auto owner = UserState::ptr::Create(ae::CreateWith{domain}.with_id(kUserId));
  owner->language = "en"; owner->note = ""; owner->release = 0; owner->clones = {};
  owner->event_prefab = prefabs->user_changed;
  apptraverse::InitializeRuntimeNode(*owner);
  owner->SetImmediateEventCompaction(false);
  owner->Change(2, "initial", 0, clone);
  owner->Change(1, "note after clone");
  owner->Change(3, "custom", 0);
  Require(owner->journal.size() == 3 && owner->journal.front().event->origin_id() == kUserChangedPrefabId &&
          owner->journal.front().event.id() != owner->journal.back().event.id(),
          "journal contains distinct native Event clones with a stable prefab origin");
  owner.Save();
  ae::Domain reloaded_domain{overlay};
  auto reloaded = apptraverse::LoadApplication<UserState>(reloaded_domain, kUserId);
  Require(reloaded->TryReplayFromBase() && reloaded->note == "note after clone" &&
          reloaded->clones.size() == 1 && reloaded->clones.front().id() == clone_id &&
          reloaded->clones.front().Load()->name == "custom",
          "stored Event clones replay without producer bindings");

  ae::RamDomainStorage local_store;
  apptraverse::OverlayDomainStorage local_overlay{local_store, runtime_prefabs, {kLocalChangedPrefabId, kDownloadChangedPrefabId}};
  ae::Domain local_domain{local_overlay};
  auto local = DeviceState::ptr::Create(ae::CreateWith{local_domain}.with_id(kLocalId));
  local->device = "test"; local->x = 0; local->y = 0; local->width = 1; local->height = 1; local->bytes_per_second = 0;
  local->event_prefab = prefabs->local_changed;
  apptraverse::InitializeRuntimeNode(*local);
  local->Change(-20, 8, 300, 240, 6000);
  auto download = DownloadNode::ptr::Create(ae::CreateWith{local_domain}.with_id(kDownloadId));
  download->state = {0, {0, "en", InstallMode::Preferred}, "idle", "", {}, {}};
  download->event_prefab = prefabs->download_changed;
  apptraverse::InitializeRuntimeNode(*download);
  download->Change({1, {1, "ru", InstallMode::Preferred}, "progress", "", {{"supply/1", 100, 20}}, {"supply/1"}});
  Require(local->journal.size() == 1 && local->journal.front().event->origin_id() == kLocalChangedPrefabId &&
          download->journal.size() == 1 && download->journal.front().event->origin_id() == kDownloadChangedPrefabId,
          "LOCAL and download producers clone their authored Event roots");
  local.Save();
  download.Save();
  Require(local_store.ReadObjectScope(local->journal.front().event.id()) == local->object_scope() &&
          local_store.ReadObjectScope(download->journal.front().event.id()) == download->object_scope() &&
          !user.state.contains(local.id()) && !user.state.contains(download.id()),
          "LOCAL journal events retain ownership outside USER");
  ae::Domain reloaded_local_domain{local_overlay};
  auto reloaded_local = apptraverse::LoadApplication<DeviceState>(reloaded_local_domain, kLocalId);
  auto reloaded_download = apptraverse::LoadApplication<DownloadNode>(reloaded_local_domain, kDownloadId);
  Require(reloaded_local->TryReplayFromBase() && reloaded_local->x == -20 &&
          reloaded_local->bytes_per_second == 6000 && reloaded_download->TryReplayFromBase() &&
          reloaded_download->state.phase == "progress" && reloaded_download->state.files.front().received == 20,
          "device frame, rate and download offsets restore through LOCAL replay");

  r0.state=r3.state;r0.object_scopes=r3.object_scopes;
  r0.state.insert(runtime_prefabs.state.begin(), runtime_prefabs.state.end());
  r0.object_scopes.insert(runtime_prefabs.object_scopes.begin(), runtime_prefabs.object_scopes.end());
  clone->RefreshInheritedBadge();
  Require(clone->badge_available && clone->badge=="S1 / prefab R3","existing clone inherits new S1 through native origin");
  Require(clone.id()==clone_id&&clone->name=="custom","clone identity and S0 override preserved");
  clone.Save();Require(user.Load({clone_id,TextObject::kClassId,1}).result==ae::DomainLoadResult::kEmpty,"inherited S1 not pinned in USER");
  auto s1_clone = ClonePrefab(domain, prefabs->text);
  s1_clone.Save();
  Require(s1_clone->owns_badge && s1_clone->badge == "S1 / prefab R3" &&
          user.Load({s1_clone.id(), TextObject::kClassId, 1}).result == ae::DomainLoadResult::kLoaded,
          "S1 clone captures its own initial state at creation");
  owner->Change(4, "unsaved user badge", 0);
  clone->RefreshInheritedBadge();
  Require(clone->badge == "unsaved user badge", "live S1 override survives a refresh before USER is saved");
  {
    ae::Domain publisher{r0};
    auto next = apptraverse::LoadApplication<TextObject>(publisher, kPrefabId);
    next->badge = "revised prefab";
    next.Save();
  }
  ae::Domain revised_domain{overlay};
  auto retained_clone = apptraverse::LoadApplication<TextObject>(revised_domain, s1_clone.id());
  retained_clone->RefreshInheritedBadge();
  auto new_clone = ClonePrefab(domain, prefabs->text);
  Require(retained_clone->badge == "S1 / prefab R3" && new_clone->badge == "revised prefab",
          "existing S1 layer beats revised prefab defaults used by new clones");
  std::cout<<"PASS native localization, full/deltas, removals, base guard, typed prefab clone, Event replay, LOCAL ownership, S1 origin and overrides, unordered/overlapping transport\n";
}
