#pragma once
#include "state_package.h"
#include "placement.h"
#include <functional>
#include "apptraverse/client_local_state.h"
#include "apptraverse/event_for.h"
#include "apptraverse/node_for.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/ui/ui_constraint_layout.h"
#ifndef UPDATE_LAB_SCHEMA
#define UPDATE_LAB_SCHEMA 1
#endif
namespace update_lab {
inline constexpr ae::ObjId kUserId{0x7b100001}, kLocalId{0x7b100002},
    kViewId{0x7b100003}, kDownloadId{0x7b100004}, kPrefabId{0x7b100010},
    kSupplyId{0x7b100011}, kBootstrapId{0x7b100012},
    kPrefabCatalogId{0x7b100013}, kUserChangedPrefabId{0x7b100014},
    kLocalChangedPrefabId{0x7b100015}, kDownloadChangedPrefabId{0x7b100016},
    kImageControlId{0x7b400001}, kLocalizedImageControlId{0x7b400002},
    kTextureVariantId{0x7b400003};
class Image : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("update_lab::Image", Image, ae::Obj, 0)
 protected:
  Image() = default;
 public:
  explicit Image(ae::ObjProp p) : Obj{p} {}
  unsigned revision{};
  Bytes jpeg;
  AE_OBJECT_REFLECT(AE_MMBR(revision), AE_MMBR(jpeg))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, revision, jpeg); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, revision, jpeg); }
};
class ImageControl : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("update_lab::ImageControl", ImageControl, ae::Obj, 0)
 protected:
  ImageControl() = default;
 public:
  explicit ImageControl(ae::ObjProp p) : Obj{p} {}
  Image::ptr image;
  AE_OBJECT_REFLECT(AE_MMBR(image))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, image); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, image); }
};
// An alternative input of Image, stored in the exact preset component.
class TextureVariant : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("update_lab::TextureVariant", TextureVariant, ae::Obj, 0)
 protected:
  TextureVariant() = default;
 public:
  explicit TextureVariant(ae::ObjProp p) : Obj{p} {}
  ae::ObjId image;
  unsigned revision{}, width{}, height{}, recipe{};
  TextureFormat format{TextureFormat::Jpeg};
  std::vector<Bytes> levels;
  AE_OBJECT_REFLECT(AE_MMBR(image), AE_MMBR(revision), AE_MMBR(width), AE_MMBR(height),
      AE_MMBR(recipe), AE_MMBR(format), AE_MMBR(levels))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, image, revision, width, height, recipe, format, levels); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, image, revision, width, height, recipe, format, levels); }
};
struct ImageData {
  std::uint32_t id{};
  unsigned revision{};
  Bytes jpeg;
};
struct ImageIdentity {
  std::uint32_t id;
  unsigned revision;
};
class LocalizedString : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("update_lab::LocalizedString", LocalizedString, ae::Obj, 0)
 protected:
  LocalizedString() = default;
 public:
  explicit LocalizedString(ae::ObjProp p) : Obj{p} {}
  std::string value;
  AE_OBJECT_REFLECT(AE_MMBR(value))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, value); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, value); }
};
class LocalizationState : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("update_lab::LocalizationState", LocalizationState, ae::Obj, 0)
 protected:
  LocalizationState() = default;
 public:
  explicit LocalizationState(ae::ObjProp p) : Obj{p} {}
  std::string locale;
  std::vector<LocalizedString::ptr> strings;
  Bytes fixture_data;
  AE_OBJECT_REFLECT(AE_MMBR(locale), AE_MMBR(strings), AE_MMBR(fixture_data))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, locale, strings, fixture_data); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, locale, strings, fixture_data); }
};
class TextObject : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("update_lab::TextObject", TextObject, ae::Obj, UPDATE_LAB_SCHEMA)
 protected:
  TextObject() = default;
 public:
  explicit TextObject(ae::ObjProp p) : Obj{p} {}
  std::string name;
#if UPDATE_LAB_SCHEMA
  AE_OBJECT_REFLECT(AE_MMBR(name), AE_MMBR(badge))
#else
  AE_OBJECT_REFLECT(AE_MMBR(name))
#endif
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, name); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, name); }
#if UPDATE_LAB_SCHEMA
  std::string badge;
  bool badge_available{false}, owns_badge{false};
  template<class D> void Load(ae::Version<1>, D& d) { d(base_, badge); badge_available = true; }
  template<class D> void Save(ae::Version<1>, D& d) const { d(base_, badge); }
  bool ShouldSaveVersion(ae::Version<1>) const { return origin_id().is_valid() ? owns_badge : badge_available; }
  void RefreshInheritedBadge();
#endif
};
class SupplyDefinition : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("update_lab::SupplyDefinition", SupplyDefinition, ae::Obj, 0)
 protected:
  SupplyDefinition() = default;
 public:
  explicit SupplyDefinition(ae::ObjProp p) : Obj{p} {}
  unsigned release;
  std::vector<std::string> languages;
  AE_OBJECT_REFLECT(AE_MMBR(release), AE_MMBR(languages))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, release, languages); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, release, languages); }
};
class UserChanged;
class UserState : public apptraverse::NodeFor<UserState> {
  APPTRAVERSE_NAMED_OBJECT("update_lab::UserState", UserState, apptraverse::Node, 1)
 protected:
  UserState() = default;
 public:
  explicit UserState(ae::ObjProp p) : NodeFor{p} {}
  std::string language, note;
  unsigned release;
  TextureQuality texture_quality{TextureQuality::Auto};
  std::vector<TextObject::ptr> clones;
  AE_OBJECT_REFLECT(AE_MMBR(language), AE_MMBR(note), AE_MMBR(release), AE_MMBR(clones), AE_MMBR(texture_quality))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, language, note, release, clones); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, language, note, release, clones); }
  template<class D> void Load(ae::Version<1>, D& d) { d(base_, texture_quality); }
  template<class D> void Save(ae::Version<1>, D& d) const { d(base_, texture_quality); }
  bool ShouldSaveVersion(ae::Version<0>) const { return true; }
  bool ShouldSaveVersion(ae::Version<1>) const { return texture_quality != TextureQuality::Auto; }
  void Apply(UserChanged const&);
  void Change(unsigned action, std::string text, unsigned value = 0, TextObject::ptr clone = {});
  ae::ObjPtr<UserChanged> event_prefab;
};
class UserChanged : public apptraverse::EventFor<UserState, UserChanged> {
  APPTRAVERSE_NAMED_OBJECT("update_lab::UserChanged", UserChanged, apptraverse::Event, 0)
 protected:
  UserChanged() = default;
 public:
  explicit UserChanged(ae::ObjProp p) : EventFor{p} {}
  unsigned action, value;
  std::string text;
  TextObject::ptr clone;
  AE_OBJECT_REFLECT(AE_MMBR(action), AE_MMBR(value), AE_MMBR(text), AE_MMBR(clone))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, action, value, text, clone); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, action, value, text, clone); }
};
class LocalChanged;
class DeviceState : public apptraverse::NodeFor<DeviceState, apptraverse::ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("update_lab::DeviceState", DeviceState, apptraverse::ClientLocalState, 0)
 protected:
  DeviceState() = default;
 public:
  explicit DeviceState(ae::ObjProp p) : NodeFor{p} {}
  std::string device;
  int x, y, width, height;
  unsigned bytes_per_second;
  AE_OBJECT_REFLECT(AE_MMBR(device), AE_MMBR(x), AE_MMBR(y), AE_MMBR(width), AE_MMBR(height), AE_MMBR(bytes_per_second))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, device, x, y, width, height, bytes_per_second); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, device, x, y, width, height, bytes_per_second); }
  void Apply(LocalChanged const&);
  void Change(int px, int py, int w, int h, unsigned rate);
  ae::ObjPtr<LocalChanged> event_prefab;
};
class LocalChanged : public apptraverse::EventFor<DeviceState, LocalChanged> {
  APPTRAVERSE_NAMED_OBJECT("update_lab::LocalChanged", LocalChanged, apptraverse::Event, 0)
 protected:
  LocalChanged() = default;
 public:
  explicit LocalChanged(ae::ObjProp p) : EventFor{p} {}
  int x, y, width, height;
  unsigned rate;
  AE_OBJECT_REFLECT(AE_MMBR(x), AE_MMBR(y), AE_MMBR(width), AE_MMBR(height), AE_MMBR(rate))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, x, y, width, height, rate); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, x, y, width, height, rate); }
};
struct FileProgress {
  std::string id;
  std::uint64_t size, received;
  AE_REFLECT_MEMBERS(id, size, received)
};
struct DownloadSnapshot {
  std::uint64_t epoch;
  Intent intent;
  std::string phase, message;
  std::vector<FileProgress> files;
  std::vector<std::string> requested;
  AE_REFLECT_MEMBERS(epoch, intent, phase, message, files, requested)
};
class DownloadChanged;
class DownloadNode : public apptraverse::NodeFor<DownloadNode, apptraverse::ClientLocalState> {
  APPTRAVERSE_NAMED_OBJECT("update_lab::DownloadNode", DownloadNode, apptraverse::ClientLocalState, 0)
 protected:
  DownloadNode() = default;
 public:
  explicit DownloadNode(ae::ObjProp p) : NodeFor{p} {}
  DownloadSnapshot state;
  AE_OBJECT_REFLECT(AE_MMBR(state))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, state); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, state); }
  void Apply(DownloadChanged const&);
  void Change(DownloadSnapshot snapshot);
  ae::ObjPtr<DownloadChanged> event_prefab;
};
class DownloadChanged : public apptraverse::EventFor<DownloadNode, DownloadChanged> {
  APPTRAVERSE_NAMED_OBJECT("update_lab::DownloadChanged", DownloadChanged, apptraverse::Event, 0)
 protected:
  DownloadChanged() = default;
 public:
  explicit DownloadChanged(ae::ObjProp p) : EventFor{p} {}
  DownloadSnapshot next;
  AE_OBJECT_REFLECT(AE_MMBR(next))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, next); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, next); }
};
class PrefabCatalog : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("update_lab::PrefabCatalog", PrefabCatalog, ae::Obj, 0)
 protected:
  PrefabCatalog() = default;
 public:
  explicit PrefabCatalog(ae::ObjProp p) : Obj{p} {}
  TextObject::ptr text;
  UserChanged::ptr user_changed;
  LocalChanged::ptr local_changed;
  DownloadChanged::ptr download_changed;
  AE_OBJECT_REFLECT(AE_MMBR(text), AE_MMBR(user_changed), AE_MMBR(local_changed), AE_MMBR(download_changed))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, text, user_changed, local_changed, download_changed); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, text, user_changed, local_changed, download_changed); }
};
struct LifecycleOffer {
  unsigned release{kLatest}, executable{};
  std::uint64_t data_bytes{}, download_bytes{};
  bool data_only{}, replace_executable{};
  AE_REFLECT_MEMBERS(release, executable, data_bytes, download_bytes, data_only, replace_executable)
};
struct DistributionView {
  std::vector<unsigned> releases;
  std::string offer;
  std::map<std::string, unsigned> installed;
  LifecycleOffer lifecycle;
  AE_REFLECT_MEMBERS(releases, offer, installed, lifecycle)
};
struct BitmapView {
  std::string bitmap, localized_bitmap;
  std::string preset;
  unsigned resolution{};
  TextureQuality quality{TextureQuality::Auto};
  AE_REFLECT_MEMBERS(bitmap, localized_bitmap, preset, resolution, quality)
};
struct ViewData {
  std::vector<std::string> text, languages, clones;
  std::vector<std::uint32_t> clone_ids;
  std::string language, note, device, detail;
  unsigned release, executable;
  int x, y, width, height;
  unsigned rate;
  bool ready, restarting, commands_done;
  DistributionView distribution;
  BitmapView artwork;
  AE_REFLECT_MEMBERS(text, languages, clones, clone_ids, language, note, device, detail,
      release, executable, x, y, width, height, rate, ready, restarting, commands_done, distribution, artwork)
};
struct Command {
  std::string action, text;
  int a, b, c, d;
  AE_REFLECT_MEMBERS(action, text, a, b, c, d)
};
class LabView : public apptraverse::NodeFor<LabView> {
  APPTRAVERSE_NAMED_OBJECT("update_lab::LabView", LabView, apptraverse::Node, 0)
 protected:
  LabView() = default;
 public:
  explicit LabView(ae::ObjProp p) : NodeFor{p} {}
  ViewData data;
  DownloadNode::ptr download;
  apptraverse::ui::UiLayoutNode layout;
  std::function<void(Command)> submit; // Model thread only; never serialized.
  AE_OBJECT_REFLECT(AE_MMBR(data), AE_MMBR(download), AE_MMBR(layout))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, data, download, layout); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, data, download, layout); }
  void Submit(Command command) { submit(std::move(command)); }
  void Changed() { NoteMaterializedChange(); }
};
void RegisterModel();
ae::RamDomainStorage BuildRuntimePrefabs(); // Executable-owned graph authored by the publisher.
ae::RamDomainStorage BuildSupply(unsigned, bool lifecycle = false); // Publisher only; not linked into consumers.
ae::RamDomainStorage BuildCompleteSupply(unsigned, std::string_view app = {}, bool install_files = false);
LanguagePack BuildLanguage(unsigned, std::string const&, std::string_view app = {});
struct DistilledRelease {
  Release definition;
  ae::RamDomainStorage embedded;
  ae::RamDomainStorage install_file;
  std::map<std::string, ae::RamDomainStorage> downloads;
  PlacementManifest placement;
};
DistilledRelease DistillRelease(unsigned, std::string_view app = {}, bool install_files = false);
ae::RamDomainStorage BuildInstalledBootstrap();
bool ReadLanguage(ae::RamDomainStorage&, Resource const&, LanguagePack&);
bool ReadImage(ae::RamDomainStorage&, ae::ObjId control, ImageData&);
bool ReadImageIdentity(ae::RamDomainStorage&, ae::ObjId control, ImageIdentity&);
TextObject::ptr ClonePrefab(ae::Domain&, TextObject::ptr const&);
}
