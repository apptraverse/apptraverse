#pragma once
#include "download.h"
#include "apptraverse/application_model_runtime.h"
#include "apptraverse/application_ui_session.h"
#include "apptraverse/overlay_domain_storage.h"
namespace update_lab {
struct Options {
  fs::path profile, install, store, health_file, export_file, import_file, snapshot_file;
  std::string provider, app, health_token, language, note, device, rename, badge;
  bool latest{false}, data_only{false};
  int release{-1}, rate{-1};
  unsigned add_clones{0}, hold_ms{0}, auto_close_ms{0};
  bool headless{false}, broken{false}, no_action{false}, suppress_health{false}, native_smoke{false};
  DeviceProfile texture_device;
  std::optional<TextureQuality> texture_quality;
  bool texture_profile_override{}, texture_on_demand{};
};
class Session {
 public:
  Session(Options, apptraverse::ApplicationModelRuntime&);
  ~Session();
  int Run(apptraverse::ApplicationPublishedCallback);
 private:
  void Submit(Command);
  void Initial();
  void Request(Intent, bool prepared = false);
  void RequestLocalRollback(Intent);
  void Discover();
  DeviceProfile TextureDevice() const;
  void RequestTexture(bool allow_local);
  void PrepareLocalTexture(InstalledImage candidate);
  void TogglePause();
  void Complete(TransferResult);
  bool Report(DownloadSnapshot);
  void Project();
  void Save(bool user = true);
  void SaveDownload();
  void LoadContent();
  void AddClone();
  void Import(fs::path const&);
  Options options_;
  apptraverse::ApplicationModelRuntime& runtime_;
  ae::RamDomainStorage backing_, prefab_backing_, user_store_, local_store_, transfer_store_, scene_store_;
  apptraverse::OverlayDomainStorage overlay_, local_overlay_, transfer_overlay_;
  ae::Domain domain_, local_domain_, transfer_domain_, scene_domain_;
  TextObject::ptr text_prefab_;
  SupplyDefinition::ptr supply_;
  UserState::ptr user_;
  DeviceState::ptr local_;
  DownloadNode::ptr download_;
  LabView::ptr view_;
  LanguagePack language_;
  std::string bitmap_, localized_bitmap_;
  bool texture_cache_missing_{};
  bool content_ready_{false}, imported_{false}, restart_{false}, initial_done_{false};
  InstalledImage installed_;
  std::vector<unsigned> available_, local_releases_;
  std::string offer_;
  LifecycleOffer lifecycle_offer_;
  bool discovering_{false};
  std::uint64_t discovery_epoch_{};
  std::unique_ptr<TransferWorker> worker_, catalog_worker_;
};
void AcknowledgeHealth(Options const&, LabView const&);
std::string InspectJson(LabView const&);
int RunNative(Options const&);
int RunHeadless(Options const&);
}
