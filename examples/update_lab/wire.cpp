#include "wire.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace update_lab {
std::optional<Frame> FrameAssembler::Receive(FramePiece const& piece) {
  constexpr std::size_t max_frame_size = 2 * kChunkSize;
  if (!piece.size || piece.size > max_frame_size || piece.bytes.empty() ||
      piece.offset >= piece.size || piece.bytes.size() > piece.size - piece.offset) return {};
  auto& assembly = pending_[piece.request];
  if (assembly.bytes.empty()) { assembly.bytes.resize(piece.size); assembly.seen.resize(piece.size, false); }
  if (assembly.bytes.size() != piece.size) return {};
  for (std::size_t i = 0; i < piece.bytes.size(); ++i) {
    auto position = piece.offset + i;
    if (assembly.seen[position]) continue;
    assembly.seen[position] = true; assembly.bytes[position] = piece.bytes[i]; ++assembly.received;
  }
  if (assembly.received == assembly.bytes.size()) {
    Frame frame;
    bool loaded = Decode(assembly.bytes, frame);
    pending_.erase(piece.request);
    if (!loaded) return {};
    return frame;
  }
  while (pending_.size() > 64) pending_.erase(pending_.begin());
  return {};
}
std::size_t FrameAssembler::buffered() const {
  std::size_t count = 0;
  for (auto const& [id, assembly] : pending_) count += assembly.received;
  return count;
}
[[noreturn]] void Fail(std::string const& message) {
  std::fprintf(stderr, "UpdateLab: %s\n", message.c_str());
  std::exit(1);
}
bool ReadFile(fs::path const& path, Bytes& bytes, std::uint64_t max) {
  std::error_code ec;
  auto size = fs::file_size(path, ec);
  if (ec || size > max) return false;
  std::ifstream input{path, std::ios::binary};
  if (!input) return false;
  Bytes next(static_cast<std::size_t>(size));
  input.read(reinterpret_cast<char*>(next.data()), static_cast<std::streamsize>(size));
  if (!input) return false;
  bytes = std::move(next);
  return true;
}
bool AtomicWrite(fs::path const& path, Bytes const& bytes) {
  std::error_code ec;
  auto parent = path.has_parent_path() ? path.parent_path() : fs::path{"."};
  fs::create_directories(parent, ec);
  if (ec) return false;
  auto temp = path;
  temp += ".pending";
#ifdef _WIN32
  HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  DWORD written = 0;
  bool ok = bytes.size() <= MAXDWORD &&
      WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
      written == bytes.size() && FlushFileBuffers(file);
  if (!CloseHandle(file)) ok = false;
  if (!ok) return false;
  // Short-lived readers (including the acceptance observer) can hold a Windows
  // rename open. Keep the committed file intact and retry only that condition.
  for (unsigned attempt = 0; attempt < 50; ++attempt) {
    if (MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    auto error = GetLastError();
    if (error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED) return false;
    Sleep(1);
  }
  return false;
#else
  int file = open(temp.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (file < 0) return false;
  std::size_t offset = 0;
  bool ok = true;
  while (offset < bytes.size()) {
    auto n = write(file, bytes.data() + offset, bytes.size() - offset);
    if (n <= 0) { ok = false; break; }
    offset += static_cast<std::size_t>(n);
  }
  if (fsync(file) != 0) ok = false;
  if (close(file) != 0) ok = false;
  if (!ok) return false;
  fs::rename(temp, path, ec);
  if (ec) return false;
  int directory = open(parent.c_str(), O_RDONLY | O_DIRECTORY);
  if (directory < 0) return false;
  ok = fsync(directory) == 0;
  close(directory);
  return ok;
#endif
}
bool CopyAtomic(fs::path const& source, fs::path const& dest) {
  Bytes bytes;
  return ReadFile(source, bytes) && AtomicWrite(dest, bytes);
}
namespace {
struct CatalogV3 {
  unsigned format, generation;
  std::vector<Release> releases;
  std::vector<Component> components;
  std::map<std::string, std::vector<unsigned>> platforms;
  AE_REFLECT_MEMBERS(format, generation, releases, components, platforms)
};
struct CatalogV4 {
  unsigned format, generation;
  std::vector<Release> releases;
  std::vector<Component> components;
  std::map<std::string, std::vector<unsigned>> platforms;
  std::map<unsigned, std::vector<unsigned>> compatible_executables;
  AE_REFLECT_MEMBERS(format, generation, releases, components, platforms, compatible_executables)
};
struct QueryV2 {
  std::string platform;
  unsigned current, executable;
  Intent target;
  std::map<std::string, unsigned> installed;
  std::map<std::string, std::uint64_t> received;
  AE_REFLECT_MEMBERS(platform, current, executable, target, installed, received)
};
struct OfferV2 {
  UpdatePlanV2 preferred;
  std::optional<std::uint64_t> data_only_remaining;
  AE_REFLECT_MEMBERS(preferred, data_only_remaining)
};
}
InstalledImage UpgradeImage(InstalledImageV2 old) {
  return {std::move(old.release), std::move(old.resources), {}};
}
InstalledImageV2 UnprofiledImage(InstalledImage const& image) {
  return {image.release, image.resources};
}
UpdatePlan UpgradePlan(UpdatePlanV2 old) {
  return {std::move(old.available), UpgradeImage(std::move(old.image)),
          std::move(old.intent), std::move(old.supply), std::move(old.resources), old.executable,
          std::move(old.executable_id), std::move(old.files), old.bytes, old.remaining, {}, 0};
}
UpdatePlanV2 UnprofiledPlan(UpdatePlan const& plan) {
  return {plan.available, UnprofiledImage(plan.image), plan.intent, plan.supply,
          plan.resources, plan.executable, plan.executable_id, plan.files, plan.bytes, plan.remaining};
}
bool ReadCatalog(Bytes const& bytes, Catalog& catalog) {
  if (!Decode(bytes, catalog) || catalog.format != kCatalogFormat) {
    CatalogV4 previous{};
    if (Decode(bytes, previous) && previous.format == 4) {
      catalog = {kCatalogFormat, previous.generation, std::move(previous.releases),
                 std::move(previous.components), std::move(previous.platforms),
                 std::move(previous.compatible_executables), {}};
    } else {
      CatalogV3 old{};
      if (!Decode(bytes, old) || old.format != 3) return false;
      catalog = {kCatalogFormat, old.generation, std::move(old.releases),
                 std::move(old.components), std::move(old.platforms), {}, {}};
    }
  }
  // Old stores can still be reopened and republished. Their backward bytes are
  // no longer part of the distributable inventory.
  std::erase_if(catalog.components, [](auto const& c) { return !ForwardDeliveryId(c.id); });
  return true;
}
Bytes EncodeInstalledImage(InstalledImage const& image) {
  if (image.texture) return Encode(image);
  return Encode(UnprofiledImage(image));
}
bool DecodeInstalledImage(Bytes const& bytes, InstalledImage& image) {
  if (Decode(bytes, image) && Encode(image) == bytes) return true;
  InstalledImageV2 old{};
  if (!Decode(bytes, old) || Encode(old) != bytes) return false;
  image = UpgradeImage(std::move(old));
  return true;
}
bool DecodeUpdatePlan(Bytes const& bytes, UpdatePlan& plan) {
  if (Decode(bytes, plan) && Encode(plan) == bytes) return true;
  UpdatePlanV2 old{};
  if (!Decode(bytes, old) || Encode(old) != bytes) return false;
  plan = UpgradePlan(std::move(old));
  return true;
}
bool DecodeUpdateOffer(Bytes const& bytes, UpdateOffer& offer) {
  if (Decode(bytes, offer) && Encode(offer) == bytes) return true;
  OfferV2 old{};
  if (!Decode(bytes, old) || Encode(old) != bytes) return false;
  offer = {UpgradePlan(std::move(old.preferred)), old.data_only_remaining};
  return true;
}
bool DecodeResolveRequest(Bytes const& bytes, ResolveRequest& query, unsigned protocol) {
  if (protocol == kDeliveryProtocol) return Decode(bytes, query);
  QueryV2 old{};
  if (protocol != kLegacyDeliveryProtocol || !Decode(bytes, old)) return false;
  query = {std::move(old.platform), old.current, old.executable, std::move(old.target),
           std::move(old.installed), std::move(old.received), {}, {}, {}, true};
  return true;
}
Bytes EncodeResolveRequest(ResolveRequest const& query, unsigned protocol) {
  if (protocol == kDeliveryProtocol) return Encode(query);
  if (protocol != kLegacyDeliveryProtocol) return {};
  return Encode(QueryV2{query.platform, query.has_current_supply ? query.current : kLatest,
                        query.executable, query.target, query.installed, query.received});
}
Bytes EncodeUpdatePlan(UpdatePlan const& plan, unsigned protocol) {
  if (protocol == kDeliveryProtocol) return Encode(plan);
  if (protocol != kLegacyDeliveryProtocol || plan.image.texture || plan.texture) return {};
  return Encode(UnprofiledPlan(plan));
}
Bytes EncodeUpdateOffer(UpdateOffer const& offer, unsigned protocol) {
  if (protocol == kDeliveryProtocol) return Encode(offer);
  if (protocol != kLegacyDeliveryProtocol || offer.preferred.image.texture || offer.preferred.texture) return {};
  return Encode(OfferV2{UnprofiledPlan(offer.preferred), offer.data_only_remaining});
}
bool ValidAppId(std::string_view app) {
  auto letter = [](char c) { return c >= 'a' && c <= 'z'; };
  return !app.empty() && app.size() <= 48 && letter(app.front()) &&
      std::all_of(app.begin(), app.end(), [&](char c) { return letter(c) || (c >= '0' && c <= '9') || c == '-'; });
}
fs::path AppStore(fs::path const& root, std::string_view app) {
  return app.empty() ? root : root / "apps" / ("app-" + std::string{app});
}
Component const* FindComponent(Catalog const& catalog, std::string const& id) {
  for (auto const& c : catalog.components) if (c.id == id) return &c;
  return nullptr;
}
Release const* FindRelease(Catalog const& catalog, unsigned id) {
  for (auto const& r : catalog.releases) if (r.id == id) return &r;
  return nullptr;
}
bool ValidPack(LanguagePack const& p, std::string const& language) {
  return p.locale == language && (p.text.size() == TextCount || p.text.size() == LifecycleTextCount) &&
      std::all_of(p.text.begin(), p.text.end(), [](auto const& s) { return !s.empty(); });
}
std::string Platform() {
#ifdef _WIN32
  return "windows-x64";
#else
  return "linux-x64";
#endif
}
std::string BinaryName() {
#ifdef _WIN32
  return "update_lab.exe";
#else
  return "update_lab";
#endif
}
std::string BinaryName(std::string_view base_name) {
  if (base_name.empty()) return BinaryName();
#ifdef _WIN32
  return std::string{base_name} + ".exe";
#else
  return std::string{base_name};
#endif
}
std::string LanguageId(unsigned r, std::string const& l) {
  return "language/" + std::to_string(r) + "/" + l;
}
std::string ExecutableId(unsigned e) {
  return ExeId(Platform(), e);
}
std::string FileId(std::string id) {
  return id + ".component";
}
FileLock::FileLock(fs::path const& path) {
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  if (ec) return;
#ifdef _WIN32
  HANDLE handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
      nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  acquired_ = handle != INVALID_HANDLE_VALUE;
  handle_ = reinterpret_cast<std::intptr_t>(handle);
#else
  handle_ = open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
  acquired_ = handle_ >= 0 && flock(static_cast<int>(handle_), LOCK_EX | LOCK_NB) == 0;
#endif
}
FileLock::~FileLock() {
#ifdef _WIN32
  if (acquired_) CloseHandle(reinterpret_cast<HANDLE>(handle_));
#else
  if (handle_ >= 0) close(static_cast<int>(handle_));
#endif
}
}
