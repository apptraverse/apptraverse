#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "aether-miscpp/reflect/reflect.h"
#include "aether-miscpp/serialization/binary_archive.h"
#include "aether-miscpp/serialization/serialization.h"

namespace update_lab {
using Bytes = std::vector<std::uint8_t>;
namespace fs = std::filesystem;
inline constexpr std::uint64_t kChunkSize = 65536;
inline constexpr std::uint64_t kMaxBlobSize = 256 * 1024 * 1024;
struct Component {
  std::string id;
  std::uint64_t size;
  std::string path; // Relative to the published store.
  AE_REFLECT_MEMBERS(id, size, path)
};
inline constexpr unsigned kCatalogFormat = 5, kDeliveryProtocol = 3, kLegacyDeliveryProtocol = 2;
inline constexpr unsigned kLatest = UINT32_MAX;
enum class TextureFormat : std::uint8_t { Jpeg, Bc1Srgb, Rgba8Srgb };
enum class TextureQuality : std::uint8_t { Auto, Low, Medium, High };
struct DeviceProfile {
  std::vector<TextureFormat> formats;
  unsigned max_texture_size{};
  bool prefer_prepared{};
  TextureQuality quality{TextureQuality::Auto};
  AE_REFLECT_MEMBERS(formats, max_texture_size, prefer_prepared, quality)
};
struct TextureSelection {
  std::string preset, component;
  unsigned revision{}, resolution{};
  TextureFormat format{TextureFormat::Jpeg};
  unsigned recipe{};
  unsigned target_resolution{};
  TextureFormat target_format{TextureFormat::Rgba8Srgb};
  AE_REFLECT_MEMBERS(preset, component, revision, resolution, format, recipe, target_resolution, target_format)
};
struct Resource {
  std::string locale, full; // An empty component ID places this root in the base image.
  unsigned root, revision;
  AE_REFLECT_MEMBERS(locale, full, root, revision)
};
struct Release {
  std::uint32_t id, executable;
  std::string supply;
  std::vector<Resource> languages;
  AE_REFLECT_MEMBERS(id, executable, supply, languages)
};
struct Catalog {
  std::uint32_t format, generation;
  std::vector<Release> releases;
  std::vector<Component> components;
  std::map<std::string, std::vector<unsigned>> platforms;
  std::map<unsigned, std::vector<unsigned>> compatible_executables;
  std::map<unsigned, std::vector<TextureSelection>> textures{};
  AE_REFLECT_MEMBERS(format, generation, releases, components, platforms, compatible_executables, textures)
};
struct LanguagePack {
  std::string locale;
  std::vector<std::string> text;
  Bytes payload; // Deliberately sizable fixture: transfer/resume is observable.
  AE_REFLECT_MEMBERS(locale, text, payload)
};
enum Text : unsigned {
  Title, Greeting, Language, Version, Note, ApplyNote, AddClone, Clone,
  Downloading, Ready, Failure, Slow, Restart, S1Label, Broken, Export, Import,
  TextCount
};
enum LifecycleText : unsigned {
  Refresh = TextCount, UpdateData, UpdateExecutable, InstalledVersion, NewVersion,
  UpToDate, Checking, Percent, LifecycleTextCount
};
// Values 0 and 1 preserve the original single-byte broken-fixture flag.
enum class InstallMode : std::uint8_t { Preferred, BrokenFixture, DataOnly, LocalRestore, LocalTexture };
struct Intent {
  std::uint32_t release;
  std::string language;
  InstallMode mode{InstallMode::Preferred};
  AE_REFLECT_MEMBERS(release, language, mode)
};
struct InstalledImage {
  Release release;
  std::map<std::string, unsigned> resources; // Includes inactive installed locales.
  std::optional<TextureSelection> texture{};
  AE_REFLECT_MEMBERS(release, resources, texture)
};
struct ResolveRequest {
  std::string platform;
  unsigned current, executable;
  Intent target;
  std::map<std::string, unsigned> installed;
  std::map<std::string, std::uint64_t> received;
  DeviceProfile device{};
  std::string preset{}, installed_texture{};
  bool has_current_supply{true};
  AE_REFLECT_MEMBERS(platform, current, executable, target, installed, received, device, preset,
                     installed_texture, has_current_supply)
};
struct Chain {
  std::string base, target;
  unsigned revision;
  std::vector<std::string> steps;
  AE_REFLECT_MEMBERS(base, target, revision, steps)
};
struct UpdatePlan {
  std::vector<unsigned> available;
  InstalledImage image;
  Intent intent;
  Chain supply;
  std::vector<Chain> resources;
  unsigned executable;
  std::string executable_id;
  std::vector<Component> files;
  std::uint64_t bytes{}, remaining{};
  std::optional<Chain> texture{};
  unsigned catalog_generation{};
  AE_REFLECT_MEMBERS(available, image, intent, supply, resources, executable,
                     executable_id, files, bytes, remaining, texture, catalog_generation)
};
struct UpdateOffer {
  UpdatePlan preferred;
  std::optional<std::uint64_t> data_only_remaining;
  AE_REFLECT_MEMBERS(preferred, data_only_remaining)
};
// Stable layouts of the unprofiled protocol and existing S0 fields.
struct InstalledImageV2 {
  Release release;
  std::map<std::string, unsigned> resources;
  AE_REFLECT_MEMBERS(release, resources)
};
struct UpdatePlanV2 {
  std::vector<unsigned> available;
  InstalledImageV2 image;
  Intent intent;
  Chain supply;
  std::vector<Chain> resources;
  unsigned executable;
  std::string executable_id;
  std::vector<Component> files;
  std::uint64_t bytes{}, remaining{};
  AE_REFLECT_MEMBERS(available, image, intent, supply, resources, executable,
                     executable_id, files, bytes, remaining)
};
InstalledImage UpgradeImage(InstalledImageV2);
InstalledImageV2 UnprofiledImage(InstalledImage const&);
UpdatePlan UpgradePlan(UpdatePlanV2);
UpdatePlanV2 UnprofiledPlan(UpdatePlan const&);
std::string Resolve(Catalog const&, ResolveRequest const&, UpdatePlan&);
unsigned TextureQualityLimit(TextureQuality quality);
TextureFormat TextureOutputFormat(DeviceProfile const&);
TextureSelection const* FindTexturePreset(std::vector<TextureSelection> const&, DeviceProfile const&,
                                          std::string_view requested = {});
std::string TextureId(unsigned release, std::string_view preset);
bool ValidTextureComponent(std::string_view component, std::string_view preset);
std::string TextureDeltaId(unsigned from, unsigned to, std::string const& preset);
Resource const* FindLanguage(Release const&, std::string const&);
std::string DeltaId(unsigned from, unsigned to, std::string const& locale = {});
bool ForwardDeliveryId(std::string_view);
std::string ExeId(std::string const& platform, unsigned version);
enum FrameKind : std::uint32_t {
  RequestChunk = 2, Chunk = 4, ServiceError = 5, ResolveUpdate = 6, UpdateResolved = 7,
  PreviewUpdate = 8, UpdateOffered = 9
};
struct Frame {
  std::uint32_t protocol, kind;
  std::string id;
  std::uint64_t chunk;
  Bytes payload;
  std::uint64_t request{0};
  AE_REFLECT_MEMBERS(protocol, kind, id, chunk, payload, request)
};
struct FramePiece {
  std::uint64_t request;
  std::uint32_t size, offset;
  Bytes bytes;
  AE_REFLECT_MEMBERS(request, size, offset, bytes)
};
// SDK messages are independently delivered. Offsets permit ordering and
// duplicate delivery to vary, without any checksum or digest.
class FrameAssembler {
 public:
  std::optional<Frame> Receive(FramePiece const&);
  std::size_t buffered() const;
  void Clear() { pending_.clear(); }
 private:
  struct Assembly { Bytes bytes; std::vector<bool> seen; std::size_t received{0}; };
  std::map<std::uint64_t, Assembly> pending_;
};
template<class T> Bytes Encode(T const& value) {
  Bytes bytes;
  ae::seri::BinaryVectorBuffer buffer{bytes};
  ae::seri::BinaryArchive archive{std::move(buffer), static_cast<std::size_t>(kMaxBlobSize)};
  if (archive.Save(value).IsErr()) return {};
  return bytes;
}
template<class T> bool Decode(Bytes bytes, T& value) {
  ae::seri::BinaryVectorBuffer buffer{bytes};
  ae::seri::BinaryArchive archive{std::move(buffer), static_cast<std::size_t>(kMaxBlobSize)};
  return archive.Load(value).IsOk();
}
bool ReadFile(fs::path const&, Bytes&, std::uint64_t max = kMaxBlobSize);
bool AtomicWrite(fs::path const&, Bytes const&);
bool CopyAtomic(fs::path const&, fs::path const&);
bool ReadCatalog(Bytes const&, Catalog&);
Bytes EncodeInstalledImage(InstalledImage const&);
bool DecodeInstalledImage(Bytes const&, InstalledImage&);
bool DecodeUpdatePlan(Bytes const&, UpdatePlan&);
bool DecodeUpdateOffer(Bytes const&, UpdateOffer&);
bool DecodeResolveRequest(Bytes const&, ResolveRequest&, unsigned protocol);
Bytes EncodeResolveRequest(ResolveRequest const&, unsigned protocol);
Bytes EncodeUpdatePlan(UpdatePlan const&, unsigned protocol);
Bytes EncodeUpdateOffer(UpdateOffer const&, unsigned protocol);
bool ValidAppId(std::string_view);
fs::path AppStore(fs::path const& root, std::string_view app);
Component const* FindComponent(Catalog const&, std::string const&);
Release const* FindRelease(Catalog const&, unsigned);
bool ValidPack(LanguagePack const&, std::string const&);
std::string Platform();
std::string BinaryName();
std::string BinaryName(std::string_view base_name);
std::string LanguageId(unsigned, std::string const&);
std::string ExecutableId(unsigned);
std::string FileId(std::string id);
[[noreturn]] void Fail(std::string const&);
class FileLock {
 public:
  explicit FileLock(fs::path const&);
  ~FileLock();
  bool acquired() const { return acquired_; }
 private:
  std::intptr_t handle_{-1};
  bool acquired_{false};
};
}
