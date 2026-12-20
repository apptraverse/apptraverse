#include "download.h"
#include "network.h"
#include "install.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif
namespace update_lab {
using Clock = std::chrono::steady_clock;
namespace {
struct ResolvedTransfer {
  Intent requested;
  InstalledImage base;
  DeviceProfile device;
  unsigned protocol{};
  UpdatePlan plan;
  AE_REFLECT_MEMBERS(requested, base, device, protocol, plan)
};
}
bool AppendDurable(fs::path const& path, Bytes const& bytes) {
#ifdef _WIN32
  HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
      OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  DWORD written = 0;
  bool ok = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
      written == bytes.size() && FlushFileBuffers(file);
  if (!CloseHandle(file)) ok = false;
  return ok;
#else
  int file = open(path.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0600);
  if (file < 0) return false;
  std::size_t offset = 0;
  bool ok = true;
  while (offset < bytes.size()) {
    auto n = write(file, bytes.data() + offset, bytes.size() - offset);
    if (n <= 0) { ok = false; break; }
    offset += static_cast<std::size_t>(n);
  }
  if (fsync(file)) ok = false;
  if (close(file)) ok = false;
  return ok;
#endif
}
TransferWorker::TransferWorker(fs::path profile, fs::path source, std::string provider, std::string app,
                               Report report, Ready ready, bool preview_worker, fs::path installation, bool telemetry_owner, std::string executable_basename, bool prepare_bitmaps, std::string registration_parent_uid)
    : profile_{std::move(profile)}, local_source_{std::move(source)}, installation_{std::move(installation)}, provider_{std::move(provider)}, app_{std::move(app)}, executable_basename_{std::move(executable_basename)}, registration_parent_uid_{std::move(registration_parent_uid)}, prepare_bitmaps_{prepare_bitmaps},
      identity_{profile_ / "local" / (preview_worker ? "catalog-identity" : "download-identity")},
      report_{std::move(report)}, ready_{std::move(ready)}, telemetry_owner_{telemetry_owner && !preview_worker}, thread_{[this] { Run(); }} {}
TransferWorker::~TransferWorker() { Stop(); }
void TransferWorker::Stop() {
  stop_ = true; condition_.notify_all();
  if (thread_.joinable()) thread_.join();
}
void TransferWorker::Begin(TransferRequest request) {
  wanted_ = request.snapshot.epoch;
  { std::lock_guard lock{mutex_}; pending_ = std::make_unique<TransferRequest>(std::move(request)); }
  condition_.notify_one();
}
void TransferWorker::Cancel(std::uint64_t next_epoch) {
  std::lock_guard lock{mutex_};
  wanted_ = next_epoch;
  pending_.reset();
}
void TransferWorker::Run() {
  while (!stop_) {
    std::unique_ptr<TransferRequest> next;
    { std::unique_lock lock{mutex_}; condition_.wait(lock, [&] { return stop_ || pending_; });
      if (stop_) return; next = std::move(pending_); }
    Transfer(std::move(*next));
  }
}
void TransferWorker::Transfer(TransferRequest request) {
  auto state = request.snapshot;
  auto canceled = [&] { return stop_.load() || wanted_.load() != state.epoch; };
  auto report = [&] { return !canceled() && report_(state); };
  auto error = [&](std::string message) {
    if (canceled()) return;
    if (request.preview) {
      ready_({state.epoch, state.intent, {}, {}, 0, true, std::move(message)});
    } else {
      state.phase = "error"; state.message = std::move(message); report();
    }
  };
  if (request.cache_only) {
    state.phase = "progress";
    state.message = "Preparing local texture";
    if (!report()) return;
    if (!PrepareBitmapCache(profile_, request.installed, ExecutableDirectory() / BitmapHelperName(executable_basename_))) {
      error("Local texture preparation failed");
      return;
    }
    if (!canceled()) {
      TransferResult result{state.epoch, state.intent};
      result.plan.image = std::move(request.installed);
      result.cache_only = true;
      ready_(std::move(result));
    }
    return;
  }
  std::unique_ptr<AetherPeer> peer;
  std::unique_ptr<Frame> incoming;
  std::uint64_t expected_request = 0;
  auto const local_store = AppStore(local_source_, app_);
  std::optional<Catalog> local_catalog;
  auto open_catalog = [&] {
    if (local_catalog) return true;
    Bytes bytes;
    Catalog catalog;
    if (!ReadFile(local_store / "catalog.bin", bytes) || !ReadCatalog(bytes, catalog)) return false;
    local_catalog = std::move(catalog);
    return true;
  };
  auto read_local_block = [&](Catalog const& catalog, std::string const& id, std::uint64_t offset,
                             std::uint64_t size, Bytes& payload) {
    auto component = FindComponent(catalog, id);
    if (!component || component->size != size || offset >= size) return false;
    std::ifstream input{local_store / component->path, std::ios::binary};
    auto count = std::min(kChunkSize, size - offset);
    payload.resize(static_cast<std::size_t>(count));
    input.seekg(static_cast<std::streamoff>(offset));
    input.read(reinterpret_cast<char*>(payload.data()), static_cast<std::streamsize>(count));
    return bool(input);
  };
  auto fetch = [&](Frame request_frame, Frame& response) -> bool {
    if (!app_.empty()) request_frame.id = "apps/" + app_ + "/" + request_frame.id;
    response = {};
    request_frame.request = static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
    expected_request = request_frame.request;
    incoming.reset();
    if (!peer) {
      if (provider_.empty()) return false;
      peer = std::make_unique<AetherPeer>(identity_, request.preview ? "update-lab-catalog" : "update-lab-downloader", telemetry_owner_, registration_parent_uid_);
      peer->Receive([&](std::string const& from, Frame frame) {
        if (from == provider_ && frame.request == expected_request) incoming = std::make_unique<Frame>(std::move(frame));
      });
    }
    auto deadline = Clock::now() + std::chrono::seconds{60};
    auto resend = Clock::time_point{};
    while (!canceled() && Clock::now() < deadline) {
      peer->Tick();
      if (peer->failed()) return false;
      if (incoming) {
        auto frame = std::move(incoming);
        if (frame->request == request_frame.request) {
          response = std::move(*frame);
          return response.protocol == request_frame.protocol && response.id == request_frame.id &&
              response.chunk == request_frame.chunk && response.kind != ServiceError;
        }
      }
      if (!peer->Endpoint().empty() && Clock::now() >= resend) {
        peer->Send(provider_, request_frame);
        resend = Clock::now() + std::chrono::seconds{2};
      }
      std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
    return false;
  };
  Frame response{};
  auto cache = Cache(profile_);
  std::error_code ec; fs::create_directories(cache, ec);
  if (ec) { error("Cache directory creation failed"); return; }

  UpdatePlan plan{};
  unsigned protocol = kDeliveryProtocol;
  auto prepared_path = cache / "prepared-plan.bin";
  auto resolved_path = cache / "resolved-plan.bin";
  Bytes prepared;
  Bytes resolved;
  ResolvedTransfer pinned;
  bool reuse = !request.preview && !request.prepared && ReadFile(resolved_path, resolved) &&
      Decode(resolved, pinned) && Encode(pinned.base) == Encode(request.installed) &&
      Encode(pinned.device) == Encode(request.device) &&
      (Encode(pinned.requested) == Encode(state.intent) || Encode(pinned.plan.intent) == Encode(state.intent));
  if (request.prepared && fs::is_regular_file(prepared_path)) {
    if (!ReadFile(prepared_path, prepared) || !DecodeUpdatePlan(prepared, plan)) { error("Prepared update unavailable"); return; }
  } else if (reuse) {
    plan = std::move(pinned.plan);
    protocol = pinned.protocol;
    state.intent = plan.intent;
  } else {
    ResolveRequest query{Platform(), request.installed.release.id, request.current_executable,
                         state.intent, request.installed.resources, {}};
    // A profile can retain its native inventory across a codec change. Credit
    // only snapshots and partial files readable by this executable.
    query.has_current_supply = HasCachedComponent(cache, request.installed.release.supply);
    query.device = request.device;
    if (request.installed.texture && HasCachedComponent(cache, request.installed.texture->component))
      query.installed_texture = request.installed.texture->component;
    for (auto& [locale, revision] : query.installed) {
      if (!HasCachedComponent(cache, LanguageId(revision, locale))) revision = kLatest;
    }
    for (auto& f : state.files) {
      auto path = cache / FileId(f.id);
      auto partial = path; partial += ".part";
      if (HasCachedComponent(cache, f.id)) f.received = f.size;
      else if (!fs::exists(partial)) f.received = 0;
      query.received[f.id] = f.received;
    }
    // Reconstructed full resources can also satisfy a later first-install plan.
    fs::recursive_directory_iterator entry{cache, ec}, end;
    for (; !ec && entry != end; entry.increment(ec)) {
      auto extension = entry->path().extension();
      if (extension != ".component" && extension != ".native") continue;
      auto id = entry->path().lexically_relative(cache).replace_extension().generic_string();
      query.received[id] = extension == ".native" ? UINT64_MAX : entry->file_size(ec);
    }
    if (ec) { error("Cannot read component cache"); return; }
    if (!request.preview) { state.phase = "catalog"; state.message.clear(); if (!report()) return; }
    bool preview_offer = request.preview && !app_.empty();
    UpdateOffer offer;
    std::string message;
    bool ok;
    if (!local_source_.empty()) {
      message = open_catalog() ? Resolve(*local_catalog, query, plan) : "Local update catalog unavailable";
      ok = message.empty();
      if (ok && preview_offer) {
        query.target = plan.intent;
        query.target.mode = InstallMode::DataOnly;
        UpdatePlan data_only;
        if (Resolve(*local_catalog, query, data_only).empty()) offer.data_only_remaining = data_only.remaining;
      }
    } else {
      auto kind = preview_offer ? PreviewUpdate : ResolveUpdate;
      auto resolve = [&](unsigned version) {
        return fetch({version, kind, "resolve-update", 0, EncodeResolveRequest(query, version)}, response) &&
            (preview_offer ? response.kind == UpdateOffered && DecodeUpdateOffer(response.payload, offer)
                           : response.kind == UpdateResolved && DecodeUpdatePlan(response.payload, plan));
      };
      ok = resolve(protocol);
      if (!ok && !request.installed.texture &&
          (response.protocol == kLegacyDeliveryProtocol ||
           (response.kind == ServiceError && std::string{response.payload.begin(), response.payload.end()}.starts_with("Incompatible")))) {
        protocol = kLegacyDeliveryProtocol;
        if (!query.has_current_supply) query.current = kLatest;
        ok = resolve(protocol);
      }
      if (ok && preview_offer) plan = std::move(offer.preferred);
      if (!ok) message = response.kind == ServiceError && !response.payload.empty()
          ? std::string(response.payload.begin(), response.payload.end())
          : "Update service unavailable" + (peer ? peer->Diagnostics() : "");
    }
    if (ok && !app_.empty() &&
        plan.image.release.supply.starts_with("supply-cache/") != request.installed.release.supply.starts_with("supply-cache/")) {
      ok = false;
      message = "The service uses a different application root placement. Use the matching application ID and catalog.";
    }
    if (request.preview) {
      if (!canceled()) ready_({state.epoch, state.intent, std::move(plan), {}, 0, true, message, offer.data_only_remaining});
      return;
    }
    if (!ok) { error(message); return; }
    if (!AtomicWrite(resolved_path, Encode(ResolvedTransfer{state.intent, request.installed,
            request.device, protocol, plan}))) { error("Cannot persist the selected distribution plan"); return; }
    state.intent = plan.intent; // Pin latest to a concrete release before the first chunk.
  }

  state.requested.clear();
  state.phase = "progress";
  std::uint64_t resumed = 0;
  for (auto const& c : plan.files) {
    state.requested.push_back(c.id);
    auto it = std::find_if(state.files.begin(), state.files.end(), [&](auto const& f) { return f.id == c.id; });
    if (it == state.files.end()) { state.files.push_back({c.id, c.size, 0}); it = std::prev(state.files.end()); }
    if (it->size != c.size) { it->size = c.size; it->received = 0; }
    if (HasCachedComponent(cache, c.id)) it->received = c.size;
    resumed += it->received;
  }
  if (!report()) return;
  for (auto const& id : state.requested) {
    auto& file = *std::find_if(state.files.begin(), state.files.end(), [&](auto const& f) { return f.id == id; });
    auto final = cache / FileId(id);
    if (HasCachedComponent(cache, id)) continue;
    fs::create_directories(final.parent_path(), ec);
    if (ec) { error("Cannot create component directory"); return; }
    auto partial = final; partial += ".part";
    // File data is flushed BEFORE the progress Event. A crash may leave an uncommitted tail.
    if (fs::exists(partial)) fs::resize_file(partial, file.received, ec);
    else if (file.received) { error("Partial component file is missing"); return; }
    if (ec) { error("Cannot truncate uncommitted tail"); return; }
    bool simulate_delay = !app_.empty() && (id.starts_with("language/") || id.starts_with("texture/"));
    auto rate = app_.empty() || simulate_delay ? request.bytes_per_second : 0;
    auto wait_for_rate = [&](Clock::time_point start, std::size_t size) {
      auto until = start + std::chrono::microseconds{size * 1000000 / rate};
      while (!canceled() && Clock::now() < until) std::this_thread::sleep_for(std::chrono::milliseconds{10});
    };
    while (file.received < file.size && !canceled()) {
      auto started = Clock::now();
      auto block = file.received / kChunkSize;
      auto block_start = block * kChunkSize;
      Bytes payload;
      if (!local_source_.empty()) {
        if (!(open_catalog() && read_local_block(*local_catalog, id, block_start, file.size, payload))) {
          error("Cannot read local component: " + id); return;
        }
      } else {
        if (!fetch({protocol, RequestChunk, id, block, {}}, response)) { error("Component download failed: " + id + (peer ? peer->Diagnostics() : "")); return; }
        if (response.kind != Chunk || response.payload.size() != std::min(kChunkSize, file.size - block_start)) {
          error("Invalid component block: " + id); return;
        }
        payload = std::move(response.payload);
      }
      // Durable demo progress may stop inside a wire block. Re-request the same
      // aligned block after restart, skip only its already persisted prefix.
      auto prefix = static_cast<std::size_t>(file.received - block_start);
      if (prefix >= payload.size()) { error("Invalid durable component offset"); return; }
      auto fresh = payload.size() - prefix;
      while (prefix < payload.size() && !canceled()) {
        auto amount = payload.size() - prefix;
        if (simulate_delay && rate) amount = std::min<std::size_t>(amount, std::max<unsigned>(1, rate / 10));
        if (simulate_delay && rate) wait_for_rate(Clock::now(), amount);
        if (canceled()) return;
        Bytes piece(payload.begin() + prefix, payload.begin() + prefix + amount);
        if (!AppendDurable(partial, piece)) { error("Partial component write failed"); return; }
        file.received += amount; prefix += amount;
        if (!report()) return;
      }
      if (!simulate_delay && rate) wait_for_rate(started, fresh);
    }
    if (canceled()) return;
    fs::rename(partial, final, ec);
    if (ec) { error("Component completion rename failed"); return; }
  }
  if (canceled()) return;
  auto materialize = [&](Chain const& chain) {
    if (chain.steps.empty() || chain.steps.front() == chain.target)
      return HasCachedComponent(cache, chain.target);
    ae::RamDomainStorage storage;
    unsigned version = 0;
    if (!LoadCachedState(cache, chain.base, storage, version)) return false;
    for (auto const& step : chain.steps) {
      Bytes delta;
      if (!ReadFile(cache / FileId(step), delta) || !ApplyStatePackage(delta, storage, version)) return false;
    }
    return version == chain.revision && SaveCachedState(cache, chain.target, storage, version);
  };
  if (!materialize(plan.supply)) { error("Cannot apply base image chain"); return; }
  for (auto const& chain : plan.resources)
    if (!materialize(chain)) { error("Cannot apply resource chain: " + chain.target); return; }
  if (plan.texture && !materialize(*plan.texture)) { error("Cannot apply texture chain: " + plan.texture->target); return; }
  Bytes exe;
  if (plan.executable != request.current_executable && !ReadFile(cache / FileId(plan.executable_id), exe)) {
    error("Executable cannot be read"); return;
  }
  // Decode resources in the transfer worker. Presenters consume only ready BMPs.
  // The helper belongs to the candidate E, including while the old E is running.
  bool needs_bitmaps = prepare_bitmaps_ || plan.image.release.supply.starts_with("supply-cache/");
  if (needs_bitmaps && plan.intent.mode != InstallMode::BrokenFixture) {
    auto helper = ExecutableDirectory() / BitmapHelperName(executable_basename_);
    if (plan.executable != request.current_executable) {
      auto slot = installation_ / "slots" / ("E" + std::to_string(plan.executable));
      if (installation_.empty() || !InstallExecutableFiles(slot, exe, plan.executable, executable_basename_)) {
        error("Cannot install candidate application and bitmap helper"); return;
      }
      helper = slot / BitmapHelperName(executable_basename_);
    }
    if (!PrepareBitmapCache(profile_, plan.image, helper)) {
      error("Bitmap cache preparation failed"); return;
    }
    if (canceled()) return;
  }
  if (!AtomicWrite(prepared_path, Encode(plan))) { error("Cannot save prepared plan"); return; }
  fs::remove(resolved_path, ec);
  TransferResult result{state.epoch, plan.intent, std::move(plan), std::move(exe), resumed, false, {}};
  state.phase = "ready";
  if (report()) ready_(std::move(result));
}
}
