#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "apptraverse/object_macros.h"
#include "aether-objects/domain_storage/ram_domain_storage.h"

namespace apptraverse::example::shared_editor {
inline constexpr ae::ObjId kEditorReleaseId{0x7e200100}, kEditorImageControlId{0x7e200101};
inline constexpr ae::ObjId kEditorControlPrefabId{0x7e203001};
inline constexpr ae::ObjId kEditorDeploymentId{0x7e200102};
class ReleaseDeployment : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::ReleaseDeployment", ReleaseDeployment, ae::Obj, 2)
 protected: ReleaseDeployment() = default;
 public:
  explicit ReleaseDeployment(ae::ObjProp p) : Obj{p} {}
  std::string accounts_uid, provider_uid, mailbox_uid, push_uid;
  std::string registration_parent_uid{"3ac93165-3d37-4970-87a6-fa4ee27744e4"};
  AE_OBJECT_REFLECT(AE_MMBR(accounts_uid), AE_MMBR(provider_uid), AE_MMBR(mailbox_uid), AE_MMBR(registration_parent_uid), AE_MMBR(push_uid))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, accounts_uid, provider_uid, mailbox_uid); push_uid.clear(); registration_parent_uid = "3ac93165-3d37-4970-87a6-fa4ee27744e4"; }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, accounts_uid, provider_uid, mailbox_uid); }
  template<class D> void Load(ae::Version<1>, D& d) { d(registration_parent_uid); }
  template<class D> void Save(ae::Version<1>, D& d) const { d(registration_parent_uid); }
  template<class D> void Load(ae::Version<2>, D& d) { d(push_uid); }
  template<class D> void Save(ae::Version<2>, D& d) const { d(push_uid); }
  bool ShouldSaveVersion(ae::Version<2>) const { return !push_uid.empty(); }
};
class ReleaseControlPrefab : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::ReleaseControlPrefab", ReleaseControlPrefab, ae::Obj, 1)
 protected: ReleaseControlPrefab() = default;
 public:
  explicit ReleaseControlPrefab(ae::ObjProp p) : Obj{p} {}
  std::string label, badge;
  bool source_s1{}, owns_badge{}; // Runtime ownership derived from native layers.
  AE_OBJECT_REFLECT(AE_MMBR(label), AE_MMBR(badge))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, label); badge.clear(); source_s1 = false; }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, label); }
  template<class D> void Load(ae::Version<1>, D& d) { d(base_, badge); source_s1 = true; }
  template<class D> void Save(ae::Version<1>, D& d) const { d(base_, badge); }
  bool ShouldSaveVersion(ae::Version<1>) const { return origin_id().is_valid() ? owns_badge : source_s1; }
};
class ReleaseImage : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::ReleaseImage", ReleaseImage, ae::Obj, 0)
 protected: ReleaseImage() = default;
 public:
  explicit ReleaseImage(ae::ObjProp p) : Obj{p} {}
  unsigned revision{};
  std::vector<std::uint8_t> png;
  AE_OBJECT_REFLECT(AE_MMBR(revision), AE_MMBR(png))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, revision, png); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, revision, png); }
};
class ReleaseImageControl : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::ReleaseImageControl", ReleaseImageControl, ae::Obj, 0)
 protected: ReleaseImageControl() = default;
 public:
  explicit ReleaseImageControl(ae::ObjProp p) : Obj{p} {}
  ReleaseImage::ptr image;
  AE_OBJECT_REFLECT(AE_MMBR(image))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, image); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, image); }
};
class ReleaseLocalization : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::ReleaseLocalization", ReleaseLocalization, ae::Obj, 0)
 protected: ReleaseLocalization() = default;
 public:
  explicit ReleaseLocalization(ae::ObjProp p) : Obj{p} {}
  std::string locale;
  std::vector<std::string> text;
  AE_OBJECT_REFLECT(AE_MMBR(locale), AE_MMBR(text))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, locale, text); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, locale, text); }
};
class ReleaseDefinition : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::ReleaseDefinition", ReleaseDefinition, ae::Obj, 1)
 protected: ReleaseDefinition() = default;
 public:
  explicit ReleaseDefinition(ae::ObjProp p) : Obj{p} {}
  unsigned release{}, executable{};
  std::vector<std::string> locales;
  ReleaseImage::ptr app_icon;
  // The R2 supply adds the actual typed ImageControl -> Image graph.
  ReleaseImageControl::ptr image_control;
  ReleaseControlPrefab::ptr control_prefab;
  ReleaseDeployment::ptr deployment;
  AE_OBJECT_REFLECT(AE_MMBR(release), AE_MMBR(executable), AE_MMBR(locales),
                    AE_MMBR(app_icon), AE_MMBR(image_control), AE_MMBR(control_prefab), AE_MMBR(deployment))
  template<class D> void Load(ae::Version<0>, D& d) {
    d(base_, release, executable, locales, app_icon, image_control);
    control_prefab.Reset();
    deployment.Reset();
  }
  template<class D> void Save(ae::Version<0>, D& d) const {
    d(base_, release, executable, locales, app_icon, image_control);
  }
  template<class D> void Load(ae::Version<1>, D& d) { d(base_, control_prefab, deployment); }
  template<class D> void Save(ae::Version<1>, D& d) const { d(base_, control_prefab, deployment); }
  bool ShouldSaveVersion(ae::Version<1>) const { return deployment.is_valid() || release >= 2; }
};
struct EditorDownloadView {
  std::string key, label, phase, message;
  std::uint64_t received{}, total{};
  AE_REFLECT_MEMBERS(key, label, phase, message, received, total)
  bool operator==(EditorDownloadView const&) const = default;
};
enum EditorUpdateText : unsigned {
  UpdateTitle, UpdateJoin, UpdateUndo, UpdateRedo, UpdateSignIn, UpdateRegister,
  UpdateSignOut, UpdateInvite, UpdateLanguage, UpdateDownloadLocale, UpdateCheck,
  UpdateDownloadRelease, UpdateApplyData, UpdateRestartApply, UpdatePause,
  UpdateResume, UpdateEmail, UpdatePassword, UpdateHostId, UpdateSharedDocument,
  UpdateReleaseCode, UpdateUseLanguage, UpdateCopyInvite, UpdateInviteCopied,
  UpdateInviteCopyFailed, UpdateGoogleSignIn, EditorUpdateTextCount
};
struct EditorUpdateView {
  unsigned installed_release{}, executable{}, candidate_release{}, candidate_executable{};
  std::string locale, desired_locale, status;
  std::vector<unsigned> available_releases;
  std::vector<std::string> available_locales, installed_locales, text;
  std::vector<EditorDownloadView> downloads;
  // Native supply storage for adoption on the GUI model worker, never a facade
  // Domain pointer. Image identity and link are in the same native graph.
  std::vector<std::uint8_t> native_supply;
  bool ready{}, candidate_ready{}, restart_required{}, can_switch{};
  AE_REFLECT_MEMBERS(installed_release, executable, candidate_release, candidate_executable,
      locale, desired_locale, status, available_releases, available_locales, installed_locales,
      text, downloads, native_supply, ready, candidate_ready, restart_required, can_switch)
  bool operator==(EditorUpdateView const&) const = default;
};
struct EditorUpdateOptions {
  std::filesystem::path profile, installation, local_store;
  std::string provider_uid;
  unsigned executable{};
  unsigned bytes_per_second{64}; // Editor demonstration: real small resource progress; zero selects full rate.
  std::function<bool()> flush_profile;
  std::string registration_parent_uid;
};
class EditorUpdateSession {
 public:
  using Changed = std::function<void()>;
  EditorUpdateSession(EditorUpdateOptions, Changed);
  ~EditorUpdateSession();
  void Start();
  void Stop();
  EditorUpdateView View() const;
  void RefreshCatalog();
  void DownloadLocale(std::string locale);
  void SelectLocale(std::string locale);
  void ChooseLocale(std::string locale);
  void DownloadRelease(unsigned release);
  void SelectCandidate();
  void Pause();
  void Resume();
  void RestartApply();
 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
void EnsureEditorReleaseRegistration();
ReleaseDeployment::ptr BuildEditorDeployment(ae::Domain&,
    std::string accounts_uid = "961699f8-680d-4fa0-88fc-9e7ddff7e2ac",
    std::string provider_uid = "a1ea11f9-68b5-4524-adbb-34ff05e595cb",
    std::string mailbox_uid = {});
ae::ObjId EditorLocaleId(std::string const& locale);
// Producer graph and native package publishing, deliberately independent of the
// collaborative editor's USER/SharedNode state.
ae::RamDomainStorage BuildEditorRelease(unsigned release, std::filesystem::path const& assets,
    std::string registration_parent_uid = {}, std::string push_uid = {});
ae::RamDomainStorage BuildEditorLocale(std::string const& locale, unsigned release = 0);
ReleaseControlPrefab::ptr CloneEditorControlPrefab(ae::Domain&);
bool UpgradeEditorControlClone(ae::Domain&, ReleaseControlPrefab&);
bool AdoptEditorReleaseSupply(ae::RamDomainStorage& backing, ae::Domain& domain,
                              std::vector<std::uint8_t> const& native,
                              ReleaseDefinition::ptr& definition);
}
