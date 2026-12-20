#include "session.h"
#include "install.h"
#include "bitmap_cache.h"
#include "native_view.h"
#include "seed.h"
#include "apptraverse/distill.h"
#include "apptraverse/runtime_node.h"
#include <algorithm>
#include <iostream>
namespace update_lab {
namespace {
void MergeInstalledBootstrap(ae::RamDomainStorage& storage) {
  ae::RamDomainStorage embedded; unsigned revision = 0;
  if (!ApplyStatePackage(Bytes{std::begin(kInstalledBootstrap), std::end(kInstalledBootstrap)}, embedded, revision))
    Fail("installed bootstrap read failed");
  storage.state.merge(embedded.state); storage.object_scopes.merge(embedded.object_scopes);
}
void IncludeRuntimePrefabs(ae::RamDomainStorage& storage, ae::RamDomainStorage const& prefabs) {
  storage.state.insert(prefabs.state.begin(), prefabs.state.end());
  storage.object_scopes.insert(prefabs.object_scopes.begin(), prefabs.object_scopes.end());
}
void SaveNative(ae::RamDomainStorage const& storage, fs::path const& profile) {
  if (!apptraverse::SaveUserStorageFile(storage, profile)) Fail("native state save failed");
}
bool ExportUser(fs::path const& path, ae::RamDomainStorage const& user, unsigned release) {
  auto package = FullState(user, release);
  return !package.empty() && AtomicWrite(path, package);
}
std::string Quote(std::string const& text) {
  std::string out{"\""};
  for (unsigned char c : text) {
    if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
    else if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else if (c == '\t') out += "\\t";
    else if (c >= 32) out += static_cast<char>(c);
  }
  return out + '"';
}
}
Session::Session(Options options, apptraverse::ApplicationModelRuntime& runtime)
    : options_{std::move(options)}, runtime_{runtime},
      overlay_{user_store_, backing_, {kPrefabId, kSupplyId, kPrefabCatalogId, kUserChangedPrefabId,
          kLocalChangedPrefabId, kDownloadChangedPrefabId}},
      local_overlay_{local_store_, prefab_backing_, {kLocalChangedPrefabId}},
      transfer_overlay_{transfer_store_, prefab_backing_, {kDownloadChangedPrefabId}},
      domain_{overlay_}, local_domain_{local_overlay_}, transfer_domain_{transfer_overlay_}, scene_domain_{scene_store_} {
  domain_.SetObjectScope(kUserId);
  local_domain_.SetObjectScope(kLocalId);
  transfer_domain_.SetObjectScope(kDownloadId);
  scene_domain_.set_parent_domain(&transfer_domain_);
  unsigned version = 0;
  bool installed_files = !options_.app.empty() && ReadInstalled(options_.profile, installed_) &&
      installed_.release.supply.starts_with("supply-cache/");
  auto embedded = installed_files ? Bytes{std::begin(kInstalledBootstrap), std::end(kInstalledBootstrap)} :
      Bytes{std::begin(kSeedSupply), std::end(kSeedSupply)};
  if (!ApplyStatePackage(embedded, backing_, version)) Fail("embedded supply load failed");
  Release seed;
  if (!Decode(Bytes{std::begin(kSeedRelease), std::end(kSeedRelease)}, seed)) Fail("embedded release load failed");
  auto cache = Cache(options_.profile);
  if (options_.app.empty() && !fs::exists(cache / FileId(seed.supply)) &&
      !AtomicWrite(cache / FileId(seed.supply), Bytes{std::begin(kSeedSupply), std::end(kSeedSupply)})) Fail("seed cache write failed");
  if (!ReadInstalled(options_.profile, installed_)) {
    if (!options_.app.empty()) Fail("Install this application with update_lab_launcher --image first");
    installed_ = {seed, {}};
    if (!WriteInstalled(options_.profile, installed_)) Fail("cannot initialize installed image");
  }
  if (!installed_files && !ReadLanguage(backing_, *FindLanguage(seed, "en"), language_))
    Fail("embedded language load failed");
  ae::RamDomainStorage installed_backing;
  if (LoadCachedState(cache, installed_.release.supply, installed_backing, version) && version == installed_.release.id) {
    // Fresh USER must clone from the installed release, including an initial
    // installation of R3, even before the saved language is materialized.
    backing_ = std::move(installed_backing);
    if (installed_files) MergeInstalledBootstrap(backing_);
    auto english = FindLanguage(installed_.release, "en");
    if (!english || !ReadLanguage(backing_, *english, language_)) Fail("application image has no English localization");
  } else if (installed_files) {
    Fail("installed application base is unavailable");
  }
  if (!ApplyStatePackage(Bytes{std::begin(kRuntimePrefabs), std::end(kRuntimePrefabs)}, prefab_backing_, version)
      || version != 0) Fail("embedded prefab catalog load failed");
  IncludeRuntimePrefabs(backing_, prefab_backing_);
  auto prefabs = apptraverse::LoadApplication<PrefabCatalog>(domain_, kPrefabCatalogId);
  text_prefab_ = prefabs->text;
  supply_ = SupplyDefinition::ptr::Declare(ae::CreateWith{domain_}.with_id(kSupplyId));
  available_ = {installed_.release.id};
  local_releases_ = LocalRollbackReleases(options_.install, options_.profile, installed_.release.id);
  if (!apptraverse::LoadUserStorageFile(user_store_, options_.profile) ||
      !apptraverse::LoadUserStorageFile(local_store_, options_.profile / "local") ||
      !apptraverse::LoadUserStorageFile(transfer_store_, options_.profile / "local" / "transfer")) Fail("profile read failed");
  if (user_store_.state.empty()) {
    user_ = UserState::ptr::Create(ae::CreateWith{domain_}.with_id(kUserId));
    user_->language = "en"; user_->note = ""; user_->release = installed_.release.id; user_->clones = {};
    auto clone = ClonePrefab(domain_, text_prefab_); clone->name = "A"; user_->clones.push_back(clone);
    clone = ClonePrefab(domain_, text_prefab_); clone->name = "B"; user_->clones.push_back(clone);
    apptraverse::InitializeRuntimeNode(*user_);
  } else user_ = apptraverse::LoadApplication<UserState>(domain_, kUserId);
  if (local_store_.state.empty()) {
    local_ = DeviceState::ptr::Create(ae::CreateWith{local_domain_}.with_id(kLocalId));
    local_->device = options_.device.empty() ? Platform() : options_.device;
    local_->x = 160; local_->y = 120;
    local_->width = options_.app.empty() ? 820 : 610;
    local_->height = options_.app.empty() ? 720 : installed_files ? 565 : 455;
    local_->bytes_per_second = options_.app.empty() ? 0 : 64 * 1024;
    apptraverse::InitializeRuntimeNode(*local_);
  } else local_ = apptraverse::LoadApplication<DeviceState>(local_domain_, kLocalId);
  if (transfer_store_.state.empty()) {
    download_ = DownloadNode::ptr::Create(ae::CreateWith{transfer_domain_}.with_id(kDownloadId));
    download_->state = {0, {0, "en", InstallMode::Preferred}, "idle", "", {}, {}};
    apptraverse::InitializeRuntimeNode(*download_);
  } else download_ = apptraverse::LoadApplication<DownloadNode>(transfer_domain_, kDownloadId);
  user_->event_prefab = prefabs->user_changed;
  local_->event_prefab = prefabs->local_changed;
  download_->event_prefab = prefabs->download_changed;
  user_->SetImmediateEventCompaction(true); local_->SetImmediateEventCompaction(true); download_->SetImmediateEventCompaction(true);
  if (fs::exists(options_.profile / "local" / "rolled-back")) {
    auto state = download_->state; ++state.epoch; state.phase = "rolled-back";
    state.message = "Executable rollback: previous USER and LOCAL restored";
    state.intent.mode = InstallMode::Preferred; download_->Change(state); SaveDownload();
    std::error_code ec; fs::remove(options_.profile / "local" / "rolled-back", ec);
  }
  view_ = LabView::ptr::Create(ae::CreateWith{scene_domain_}.with_id(kViewId));
  view_->download = download_;
  view_->submit = [this](Command c) { Submit(std::move(c)); };
  view_->data = {{}, {}, {}, {}, "", "", "", "", 0, UPDATE_LAB_EXECUTABLE, 0, 0, 820, 720, 0, false, false, false};
  // This root is a runtime projection, not a persisted history owner.
  // A crash can separate the two native file replacements. Finish the durable
  // decision before the first publication, including an offline trial boot.
  auto const& transfer = download_->state;
  Installation journal;
  bool local_restore_ready = transfer.intent.mode != InstallMode::LocalRestore ||
      (LoadInstallation(options_.install, journal) && journal.phase == "trial" &&
       journal.candidate_version == UPDATE_LAB_EXECUTABLE);
  if (local_restore_ready && (transfer.phase == "ready" || transfer.phase == "staged")) {
    Bytes bytes;
    UpdatePlan prepared{};
    auto plan_path = transfer.intent.mode == InstallMode::LocalRestore ? "local-restore-plan.bin" : "prepared-plan.bin";
    if (ReadFile(cache / plan_path, bytes) &&
        DecodeUpdatePlan(bytes, prepared) && prepared.executable == UPDATE_LAB_EXECUTABLE &&
        prepared.intent.release == transfer.intent.release && prepared.intent.language == transfer.intent.language &&
        prepared.intent.mode == transfer.intent.mode) {
      TransferResult recovered{transfer.epoch, prepared.intent, std::move(prepared), {}, 0, false, {}};
      if (recovered.plan.image.release.supply.starts_with("supply-cache/") &&
          !PrepareBitmapCache(options_.profile, recovered.plan.image, ExecutableDirectory() / BitmapHelperName()))
        Fail("prepared bitmap cache repair failed");
      recovered.resumed_bytes = recovered.plan.bytes;
      Complete(std::move(recovered));
      return;
    }
  }
  LoadContent(); Project();
}
Session::~Session() = default;
void Session::SaveDownload() { download_.Save(); SaveNative(transfer_store_, options_.profile / "local" / "transfer"); }
void Session::Save(bool save_user) {
  if (save_user && !imported_) { user_.Save(); SaveNative(user_store_, options_.profile); }
  local_.Save(); SaveNative(local_store_, options_.profile / "local");
  SaveDownload();
}
void Session::LoadContent() {
  auto const& image = installed_.release;
  content_ready_ = false;
  bitmap_.clear(); localized_bitmap_.clear();
  texture_cache_missing_ = false;
  if (image.id != user_->release || image.executable != UPDATE_LAB_EXECUTABLE) return;
  auto resource = FindLanguage(image, user_->language);
  if (!resource) return;
  auto cache = Cache(options_.profile);
  unsigned version = 0;
  if (!LoadCachedState(cache, image.supply, backing_, version) || version != image.id) return;
  IncludeRuntimePrefabs(backing_, prefab_backing_);
  if (image.supply.starts_with("supply-cache/")) MergeInstalledBootstrap(backing_);
  // Resolve direct links after composing every installed ownership partition.
  // A control and its image may belong to different declared placements.
  for (auto const& [locale, installed_revision] : installed_.resources) {
    auto part = FindLanguage(image, locale);
    if (!part || part->revision != installed_revision) return;
    if (part->full.empty()) continue;
    ae::RamDomainStorage downloaded;
    unsigned revision = 0;
    if (!LoadCachedState(cache, part->full, downloaded, revision) || revision != part->revision) return;
    for (auto const& [id, classes] : downloaded.state) {
      if (backing_.state.contains(id) && backing_.state.at(id) != classes) return;
      backing_.state[id] = classes;
    }
    backing_.object_scopes.insert(downloaded.object_scopes.begin(), downloaded.object_scopes.end());
  }
  if (!resource->full.empty() && !installed_.resources.contains(resource->locale)) return;
  if (!ReadLanguage(backing_, *resource, language_)) return;
  if (!options_.app.empty() && language_.text.size() != LifecycleTextCount) return;
  auto bitmap = [&](ae::RamDomainStorage& storage, ae::ObjId control, std::string& path) {
    ImageIdentity image;
    if (!ReadImageIdentity(storage, control, image)) return true; // Historical images have no artwork roots.
    auto texture = control == kImageControlId && installed_.texture ? &*installed_.texture : nullptr;
    auto file = texture ? TextureBitmapPath(options_.profile, image.id, *texture)
                        : BitmapCachePath(options_.profile, image.id, image.revision);
    if (texture ? !HasPreparedTexture(options_.profile, image.id, *texture) : !HasCachedBitmap(file)) {
      if (!options_.texture_on_demand || !installed_.texture) return false;
      texture_cache_missing_ = true;
      return true;
    }
    auto utf8 = file.u8string();
    path.assign(utf8.begin(), utf8.end());
    return true;
  };
  if (!bitmap(backing_, kImageControlId, bitmap_)) return;
  auto localized_scope = backing_.object_scopes.find(kLocalizedImageControlId);
  if (localized_scope != backing_.object_scopes.end() && localized_scope->second.root_id == ae::ObjId{resource->root} &&
      !bitmap(backing_, kLocalizedImageControlId, localized_bitmap_)) return;
#if UPDATE_LAB_SCHEMA
  for (auto const& clone : user_->clones) clone.Load()->RefreshInheritedBadge();
#endif
  content_ready_ = true;
}
void Session::Project() {
  auto& data = view_->data;
  data.text = language_.text;
  auto definition = supply_;
  data.languages = definition.Load()->languages;
  data.language = content_ready_ ? user_->language : "";
  data.note = user_->note; data.device = local_->device;
  data.release = user_->release; data.executable = UPDATE_LAB_EXECUTABLE;
  data.x = local_->x; data.y = local_->y; data.width = local_->width; data.height = local_->height;
  data.rate = local_->bytes_per_second; data.ready = content_ready_; data.restarting = restart_; data.commands_done = initial_done_ && !discovering_;
  auto& releases = data.distribution.releases;
  releases = local_releases_;
  releases.push_back(installed_.release.id);
  for (auto release : available_) if (release > installed_.release.id) releases.push_back(release);
  std::sort(releases.begin(), releases.end());
  releases.erase(std::unique(releases.begin(), releases.end()), releases.end());
  data.distribution.offer = offer_; data.distribution.installed = installed_.resources;
  data.distribution.lifecycle = lifecycle_offer_;
  auto texture_preset = installed_.texture ? installed_.texture->preset : std::string{};
  if (view_->layout.children.empty() || data.artwork.preset.empty() != texture_preset.empty() ||
      data.artwork.bitmap.empty() != bitmap_.empty() ||
      data.artwork.localized_bitmap.empty() != localized_bitmap_.empty()) {
    view_->layout = BuildWindowLayout(!options_.app.empty(), !bitmap_.empty(), !localized_bitmap_.empty(),
        !texture_preset.empty());
  }
  data.artwork = {bitmap_, localized_bitmap_, std::move(texture_preset),
      installed_.texture ? installed_.texture->target_resolution : 0, user_->texture_quality};
  data.clones.clear();
  data.clone_ids.clear();
#if UPDATE_LAB_SCHEMA
  bool show_badge = content_ready_ &&
      backing_.Load({text_prefab_.id(), TextObject::kClassId, 1}).result == ae::DomainLoadResult::kLoaded;
#endif
  for (auto const& c : user_->clones) {
    data.clone_ids.push_back(c.id().id());
    auto clone = c.Load();
    std::string value = clone->name;
#if UPDATE_LAB_SCHEMA
    if (show_badge && clone->badge_available) value += "  [" + clone->badge + "]";
#endif
    data.clones.push_back(value);
  }
  data.detail = download_->state.phase + ": " + download_->state.message;
  view_->Changed();
}
void Session::AddClone() {
  auto clone = ClonePrefab(domain_, text_prefab_);
  user_->Change(2, std::to_string(user_->clones.size() + 1), 0, std::move(clone));
}
void Session::Initial() {
  if (initial_done_) return;
  initial_done_ = true;
  bool requested = false;
  if (!options_.no_action) {
    if (!options_.import_file.empty()) { Import(options_.import_file); return; }
    if (options_.texture_quality) user_->Change(5, {}, static_cast<unsigned>(*options_.texture_quality));
    if (options_.rate >= 0) local_->Change(local_->x, local_->y, local_->width, local_->height, static_cast<unsigned>(options_.rate));
    if (!options_.note.empty()) user_->Change(1, options_.note);
    for (unsigned n = 0; n < options_.add_clones; ++n) AddClone();
    if (!options_.rename.empty()) user_->Change(3, options_.rename, 0);
#if UPDATE_LAB_SCHEMA
    if (!options_.badge.empty()) user_->Change(4, options_.badge, 0);
#endif
    if (options_.latest || options_.release >= 0 || !options_.language.empty() || options_.broken) {
      unsigned release = options_.release >= 0 ? static_cast<unsigned>(options_.release) : user_->release;
      std::string language = options_.language.empty() ? user_->language : options_.language;
      if (options_.latest) release = kLatest;
      bool language_only = !options_.app.empty() && !options_.latest && options_.release < 0 && !options_.broken;
      auto mode = options_.broken ? InstallMode::BrokenFixture :
          (options_.data_only || language_only) ? InstallMode::DataOnly : InstallMode::Preferred;
      Request({release, language, mode});
      requested = true;
    }
  }
  if (!requested && download_->state.phase == "error" && download_->state.intent.mode == InstallMode::LocalRestore) {
    auto state = download_->state;
    state.phase = "idle";
    state.message.clear();
    state.intent = {installed_.release.id, user_->language};
    download_->Change(std::move(state)); SaveDownload();
  }
  auto const& phase = download_->state.phase;
  bool pending = phase == "queued" || phase == "catalog" || phase == "progress" || phase == "paused" ||
      phase == "ready" || phase == "staged";
  if (!requested && installed_.texture && download_->state.intent.mode == InstallMode::LocalTexture) {
    RequestTexture(true);
    requested = true;
  }
  bool texture_options = !options_.no_action && (options_.texture_profile_override || options_.texture_quality);
  bool reselect_texture = false;
  if (!options_.no_action && installed_.texture && (!options_.provider.empty() || !options_.store.empty())) {
    auto const& device = options_.texture_device;
    auto const& texture = *installed_.texture;
    auto accepts = [&](TextureFormat format) {
      return std::find(device.formats.begin(), device.formats.end(), format) != device.formats.end();
    };
    reselect_texture = !accepts(texture.format) ||
        (texture.target_format == TextureFormat::Bc1Srgb && !accepts(TextureFormat::Bc1Srgb)) ||
        texture.target_resolution > device.max_texture_size;
  }
  if (!requested && !pending && installed_.texture && (texture_options || texture_cache_missing_ || reselect_texture)) {
    if (reselect_texture)
      RequestTexture(false);
    else if (texture_cache_missing_ && !texture_options)
      PrepareLocalTexture(installed_);
    else
      RequestTexture(!options_.texture_profile_override);
    requested = true;
  }
  if (!requested && (download_->state.phase == "queued" || download_->state.phase == "catalog" ||
      download_->state.phase == "progress" || download_->state.phase == "ready" || download_->state.phase == "staged" || download_->state.phase == "error")) {
    Request(download_->state.intent, download_->state.phase == "staged" || download_->state.phase == "ready");
  } else if (!requested && !content_ready_ && download_->state.phase != "paused") {
    auto mode = options_.app.empty() ? InstallMode::Preferred : InstallMode::DataOnly;
    Request({user_->release, user_->language, mode});
  } else if (!requested && (!options_.no_action || (!options_.headless && !options_.app.empty()))) {
    Discover();
  }
  if (!options_.export_file.empty() && content_ready_ &&
      (download_->state.phase == "idle" || download_->state.phase == "activated" || download_->state.phase == "rolled-back")) {
    Save(); if (!ExportUser(options_.export_file, user_store_, user_->release)) Fail("export failed");
  }
  Project();
}
DeviceProfile Session::TextureDevice() const {
  auto profile = options_.texture_device;
  profile.quality = user_->texture_quality;
  return profile;
}
void Session::PrepareLocalTexture(InstalledImage candidate) {
  auto state = download_->state;
  ++state.epoch;
  state.intent = {installed_.release.id, user_->language, InstallMode::LocalTexture};
  state.phase = "queued"; state.message.clear(); state.requested.clear();
  download_->Change(state); SaveDownload();
  worker_->Begin({state, std::move(candidate), UPDATE_LAB_EXECUTABLE, 0, false, false, TextureDevice(), true});
  Project();
}
void Session::RequestTexture(bool allow_local) {
  if (!installed_.texture) return;
  auto profile = TextureDevice();
  auto desired = std::min(profile.max_texture_size, TextureQualityLimit(profile.quality));
  auto const& selected = *installed_.texture;
  bool compatible = std::find(profile.formats.begin(), profile.formats.end(), selected.format) != profile.formats.end();
  bool online_source = !options_.provider.empty() || !options_.store.empty();
  auto const& transfer = download_->state;
  bool active = transfer.phase == "queued" || transfer.phase == "catalog" || transfer.phase == "progress";
  if (transfer.phase == "paused") return;
  if (active && transfer.intent.mode != InstallMode::LocalTexture &&
      (transfer.intent.release != installed_.release.id || transfer.intent.language != user_->language)) {
    Request(transfer.intent);
    return;
  }
  if (!online_source || (compatible && allow_local && desired <= selected.resolution)) {
    auto candidate = installed_;
    if (compatible) {
      candidate.texture->target_resolution = std::min(desired, selected.resolution);
      candidate.texture->target_format = TextureOutputFormat(profile);
    }
    if (texture_cache_missing_ || candidate.texture->target_resolution != selected.target_resolution ||
        candidate.texture->target_format != selected.target_format) {
      PrepareLocalTexture(std::move(candidate));
      return;
    }
    if (active || transfer.intent.mode == InstallMode::LocalTexture) {
      auto state = download_->state;
      worker_->Cancel(++state.epoch);
      state.phase = "idle";
      state.message.clear();
      state.requested.clear();
      state.intent = {installed_.release.id, user_->language};
      download_->Change(state); SaveDownload();
    }
    return;
  }
  if (online_source) Request({installed_.release.id, user_->language, InstallMode::DataOnly});
}
void Session::Discover() {
  if (options_.store.empty() && options_.provider.empty()) return;
  discovering_ = true;
  auto state = download_->state;
  state.epoch = ++discovery_epoch_;
  state.intent = {kLatest, user_->language};
  catalog_worker_->Begin({state, installed_, UPDATE_LAB_EXECUTABLE, 0, true, false, TextureDevice()});
}
void Session::Request(Intent intent, bool prepared) {
  if (intent.release < installed_.release.id || intent.mode == InstallMode::LocalRestore) {
    RequestLocalRollback(std::move(intent));
    return;
  }
  auto state = download_->state; ++state.epoch; state.intent = std::move(intent);
  if (!prepared) state.phase = "queued";
  state.message.clear(); state.requested.clear();
  download_->Change(state); SaveDownload();
  worker_->Begin({state, installed_, UPDATE_LAB_EXECUTABLE, local_->bytes_per_second, false, prepared, TextureDevice()});
  Project();
}
void Session::RequestLocalRollback(Intent intent) {
  auto state = download_->state;
  worker_->Cancel(++state.epoch);
  intent.mode = InstallMode::LocalRestore;
  state.intent = intent;
  state.requested.clear();
  auto reject = [&](std::string message) {
    state.phase = "error";
    state.message = std::move(message);
    download_->Change(state); SaveDownload(); Project();
  };
  InstalledImage archived;
  if (intent.release >= installed_.release.id ||
      !ReadLocalRelease(options_.install, options_.profile, intent.release, archived)) {
    reject("Release is not a locally retained rollback point");
    return;
  }
  auto language = FindLanguage(archived.release, intent.language);
  if (!language || (!language->full.empty() && !archived.resources.contains(intent.language)))
    intent.language = "en";

  UpdatePlan plan{};
  plan.available = available_;
  plan.intent = intent;
  plan.executable = archived.release.executable;
  plan.image = std::move(archived);
  plan.supply = {"", plan.image.release.supply, plan.image.release.id, {}};
  if (!RememberLocalRelease(options_.install, installed_) ||
      !AtomicWrite(Cache(options_.profile) / "local-restore-plan.bin", Encode(plan))) {
    reject("Cannot prepare the local rollback point");
    return;
  }
  state.intent = intent;
  state.phase = "ready";
  state.message.clear();
  download_->Change(state);
  Save();
  if (!StageLocalRelease(options_.install, options_.profile, plan.image)) {
    reject("Cannot stage the local rollback point");
    return;
  }
  state.phase = "staged";
  download_->Change(state); SaveDownload();
  restart_ = true;
  Project();
}
void Session::TogglePause() {
  auto state = download_->state;
  if (state.phase == "paused") {
    if (state.intent.mode == InstallMode::LocalTexture) {
      state.phase = "queued";
      download_->Change(state);
      RequestTexture(true);
      return;
    }
    ++state.epoch;
    state.phase = "queued";
    download_->Change(state);
    SaveDownload();
    worker_->Begin({state, installed_, UPDATE_LAB_EXECUTABLE, local_->bytes_per_second, false, false, TextureDevice()});
    return;
  }
  if (state.phase != "queued" && state.phase != "catalog" && state.phase != "progress") return;
  worker_->Cancel(++state.epoch);
  state.phase = "paused";
  download_->Change(state);
  SaveDownload();
}
bool Session::Report(DownloadSnapshot state) {
  bool accepted = false;
  runtime_.SyncPost([&, state = std::move(state)](ae::Domain&) {
    if (state.epoch != download_->state.epoch) return;
    download_->Change(state); SaveDownload(); Project(); accepted = true;
  });
  return accepted;
}
void Session::Complete(TransferResult result) {
  if (result.preview) {
    if (result.epoch != discovery_epoch_) return;
    discovering_ = false;
    if (result.error.empty()) {
      available_ = result.plan.available;
      offer_ = "R" + std::to_string(result.plan.intent.release) + " / E" + std::to_string(result.plan.executable)
        + (result.plan.executable_id.empty() ? " · " : " · EXE · ") + std::to_string(result.plan.remaining) + " B";
      lifecycle_offer_ = {result.plan.intent.release, result.plan.executable,
          result.data_only_remaining.value_or(0), result.plan.remaining,
          result.data_only_remaining.has_value() && result.plan.intent.release > user_->release,
          !result.plan.executable_id.empty()};
    } else {
      lifecycle_offer_ = {};
      offer_ = result.error;
    }
    Project(); return;
  }
  if (result.epoch != download_->state.epoch) return;
  if (result.cache_only) {
    installed_ = std::move(result.plan.image);
    if (!WriteInstalled(options_.profile, installed_)) Fail("cannot save prepared texture selection");
    LoadContent();
    auto state = download_->state;
    state.phase = texture_cache_missing_ || !content_ready_ ? "error" : "activated";
    state.message = state.phase == "activated" ? "Local texture ready" : "Local texture output missing";
    state.intent = {installed_.release.id, user_->language};
    download_->Change(state); Save();
    Project();
    return;
  }
  available_ = result.plan.available;
  if (installed_.release.id != result.plan.image.release.id &&
      !RememberLocalRelease(options_.install, installed_)) {
    auto state = download_->state;
    state.phase = "error";
    state.message = "Cannot retain the active release for local rollback";
    download_->Change(state); SaveDownload(); Project(); return;
  }
  if (result.plan.executable != UPDATE_LAB_EXECUTABLE) {
    Save();
    if (options_.install.empty() || !StageExecutable(options_.install, options_.profile, result.executable, result.plan.executable)) {
      auto state = download_->state; state.phase = "error"; state.message = "Start with update_lab_launcher to install an executable";
      download_->Change(state); SaveDownload(); Project(); return;
    }
    auto state = download_->state; state.phase = "staged";
    download_->Change(state); SaveDownload(); restart_ = true; Project(); return;
  }
  // The persisted ready intent and prepared plan replay an interrupted activation.
  installed_ = result.plan.image;
  local_releases_ = LocalRollbackReleases(options_.install, options_.profile, installed_.release.id);
  if (!WriteInstalled(options_.profile, installed_)) Fail("installed inventory save failed");
  user_->Change(0, result.intent.language, result.intent.release);
  LoadContent();
  if (!content_ready_) Fail("prepared image activation failed");
  Save();
  auto state = download_->state; state.phase = "activated";
  state.message = result.intent.mode == InstallMode::LocalRestore
      ? "Restored from the local release history"
      : "resumed=" + std::to_string(result.resumed_bytes) +
        (result.plan.supply.steps.empty() ? "; current" : result.plan.supply.base.empty() ? "; full" : "; delta");
  download_->Change(state); SaveDownload();
  lifecycle_offer_ = {};
  offer_.clear();
  if (initial_done_ && !options_.app.empty() && !options_.headless) Discover();
  else {
    if (catalog_worker_) catalog_worker_->Cancel(++discovery_epoch_);
    discovering_ = false;
  }
  Project();
  if (!options_.export_file.empty() && !ExportUser(options_.export_file, user_store_, user_->release)) Fail("export failed");
}
void Session::Import(fs::path const& path) {
  Bytes bytes; ae::RamDomainStorage imported; unsigned version = 0;
  if (!ReadFile(path, bytes) || !ApplyStatePackage(bytes, imported, version) || !imported.state.contains(kUserId)) Fail("USER import failed");
  if (version < installed_.release.id) {
    // Import moves USER data. Keep the device on its current release when the
    // export came from an older installation.
    apptraverse::OverlayDomainStorage imported_overlay{imported, backing_, {kPrefabCatalogId, kUserChangedPrefabId}};
    ae::Domain imported_domain{imported_overlay};
    imported_domain.SetObjectScope(kUserId);
    auto user = apptraverse::LoadApplication<UserState>(imported_domain, kUserId);
    auto prefabs = apptraverse::LoadApplication<PrefabCatalog>(imported_domain, kPrefabCatalogId);
    user->event_prefab = prefabs->user_changed;
    user->SetImmediateEventCompaction(true);
    auto language = FindLanguage(installed_.release, user->language) ? user->language : "en";
    user->Change(0, std::move(language), installed_.release.id);
    user.Save();
  }
  auto state = download_->state;
  ++state.epoch; state.phase = "idle"; state.message.clear(); state.requested.clear();
  download_->Change(state);
  Save(false); SaveNative(imported, options_.profile);
  imported_ = true; restart_ = true; Project();
}
void Session::Submit(Command command) {
  if (command.action == "initial") { Initial(); return; }
  if (command.action == "frame") {
    if (local_->x == command.a && local_->y == command.b && local_->width == command.c &&
        local_->height == command.d) return;
    local_->Change(command.a, command.b, command.c, command.d, local_->bytes_per_second);
    if (restart_ && !imported_) {
      // The native close records the final device frame before the launcher
      // starts the candidate. Its rollback must restore that frame too.
      Save(false);
      if (!RefreshStagedLocalState(options_.install, options_.profile)) Fail("staged LOCAL snapshot update failed");
    } else if (!restart_) Project();
    return;
  }
  if (restart_) return;
  if (command.action == "pause-download") TogglePause();
  else if (command.action == "texture-quality" && installed_.texture) {
    auto next = (static_cast<unsigned>(user_->texture_quality) + 1) %
        (static_cast<unsigned>(TextureQuality::High) + 1);
    user_->Change(5, {}, next);
    Save();
    RequestTexture(true);
  }
  else if (command.action == "language") {
    auto mode = options_.app.empty() ? InstallMode::Preferred : InstallMode::DataOnly;
    Request({user_->release, command.text, mode});
  } else if (command.action == "refresh") Discover();
  else if (command.action == "update-data" && lifecycle_offer_.data_only)
    Request({lifecycle_offer_.release, user_->language, InstallMode::DataOnly});
  else if (command.action == "update-executable" && lifecycle_offer_.replace_executable)
    Request({lifecycle_offer_.release, user_->language});
  else if (command.action == "release") {
    unsigned release = static_cast<unsigned>(command.a);
    Request({release, user_->language});
  } else if (command.action == "broken") Request({user_->release, user_->language, InstallMode::BrokenFixture});
  else if (command.action == "note") user_->Change(1, command.text);
  else if (command.action == "clone") AddClone();
  else if (command.action == "rate") {
    local_->Change(local_->x, local_->y, local_->width, local_->height, static_cast<unsigned>(command.a));
    if (download_->state.phase == "progress" || download_->state.phase == "catalog") Request(download_->state.intent);
  } else if (command.action == "export") {
    Save(); if (!ExportUser(fs::u8path(command.text), user_store_, user_->release)) Fail("USER export failed");
  } else if (command.action == "import") { Import(fs::u8path(command.text)); return; }
  Project();
}
int Session::Run(apptraverse::ApplicationPublishedCallback published) {
  auto complete = [this](TransferResult result) {
    runtime_.Post([this, result = std::move(result)](ae::Domain&) mutable { Complete(std::move(result)); });
  };
  worker_ = std::make_unique<TransferWorker>(options_.profile, options_.store, options_.provider, options_.app,
      [this](DownloadSnapshot s) { return Report(std::move(s)); }, complete, false, options_.install);
  catalog_worker_ = std::make_unique<TransferWorker>(options_.profile, options_.store, options_.provider, options_.app,
      TransferWorker::Report{}, complete, true);
  runtime_.Run(scene_domain_, *view_, std::move(published));
  catalog_worker_->Stop();
  worker_->Stop(); Save(); return restart_ ? 42 : download_->state.phase == "error" ? 2 : 0;
}
void AcknowledgeHealth(Options const& options, LabView const& view) {
  auto const& phase = view.download->state.phase;
  if (options.suppress_health || options.health_file.empty() || !view.data.ready ||
      (!view.data.commands_done && (options.app.empty() || options.headless)) || view.data.restarting ||
      (phase != "idle" && phase != "activated" && phase != "rolled-back" && phase != "paused")) return;
  if (!fs::exists(options.health_file) && !AtomicWrite(options.health_file, Bytes{options.health_token.begin(), options.health_token.end()})) Fail("health acknowledgement write failed");
}
std::string InspectJson(LabView const& view) {
  auto const& d = view.data; auto const& state = view.download->state;
  std::string result = "{\"release\":" + std::to_string(d.release) + ",\"executable\":" + std::to_string(d.executable) +
      ",\"language\":" + Quote(d.language) + ",\"note\":" + Quote(d.note) + ",\"device\":" + Quote(d.device) +
      ",\"rate\":" + std::to_string(d.rate) + ",\"greeting\":" + Quote(d.text[Greeting]) + ",\"offer\":" + Quote(d.distribution.offer) +
      ",\"commands_done\":" + (d.commands_done ? "true" : "false") +
      ",\"bitmap\":" + Quote(d.artwork.bitmap) + ",\"localized_bitmap\":" + Quote(d.artwork.localized_bitmap) +
      ",\"texture_preset\":" + Quote(d.artwork.preset) + ",\"texture_resolution\":" + std::to_string(d.artwork.resolution) +
      ",\"texture_quality\":" + std::to_string(static_cast<unsigned>(d.artwork.quality)) +
      ",\"ready\":" + (d.ready ? "true" : "false") + ",\"phase\":" + Quote(state.phase) + ",\"message\":" + Quote(state.message) + ",\"clones\":[";
  for (std::size_t i = 0; i < d.clones.size(); ++i) { if (i) result += ','; result += Quote(d.clones[i]); }
  result += "],\"clone_ids\":[";
  for (std::size_t i = 0; i < d.clone_ids.size(); ++i) { if(i) result += ','; result += std::to_string(d.clone_ids[i]); }
  result += "],\"requested\":[";
  for (std::size_t i = 0; i < state.requested.size(); ++i) {
    if (i) result += ',';
    result += Quote(state.requested[i]);
  }
  result += "],\"installed\":{";
  bool first = true;
  for (auto const& [locale, rev] : d.distribution.installed) {
    if (!first) result += ',';
    result += Quote(locale) + ":" + std::to_string(rev);
    first = false;
  }
  result += "},\"files\":[";
  for (std::size_t i = 0; i < state.files.size(); ++i) {
    if (i) result += ',';
    auto const& f = state.files[i];
    result += "{\"id\":" + Quote(f.id) + ",\"received\":" + std::to_string(f.received) + ",\"size\":" + std::to_string(f.size) + '}';
  }
  auto const& offer = d.distribution.lifecycle;
  result += "],\"update\":{\"release\":" + std::to_string(offer.release) +
      ",\"executable\":" + std::to_string(offer.executable) +
      ",\"data_only\":" + (offer.data_only ? "true" : "false") +
      ",\"replace_executable\":" + (offer.replace_executable ? "true" : "false") +
      ",\"data_bytes\":" + std::to_string(offer.data_bytes) +
      ",\"download_bytes\":" + std::to_string(offer.download_bytes) + "}";
  return result + "}";
}
}
