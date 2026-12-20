#pragma once
#include "editor_ui_model.h"
#include "apptraverse/model_object_proxy.h"

namespace apptraverse::example::shared_editor::gui {
class Session {
 public:
  Session(std::filesystem::path profile, std::string name, bool host,
          std::string invite, std::function<void()> changed,
          EditorSession::PrepareProfile prepare = {},
          EditorSession::FlushProfile flush = {},
          EditorSession::AdaptersFactory adapters = {});
  ~Session();
  void EnableOfflineAudit();
  void EnableNativeInputBatching();
  void Start();
  void Stop();
  void ConfigureMailbox(std::string service_uid);
  void ConfigurePush(std::string service_uid);
  void UpdatePushToken(std::string provider, std::string address);
  void RemovePushToken();
  void SetTelemetryBuild(EditorTelemetryBuild build);
  void ConfigureAccounts(std::string service_uid);
  void ConfigureGoogle(GoogleBrowserOptions options);
  void ConfigureUpdates(EditorUpdateOptions options);
  void SetExecutableRevision(unsigned revision);
  void Checkpoint(std::function<void(bool)> completion);
  void RemountPresentation();
  // Explicit diagnostic hooks, configured before Start. Captures and faults
  // stay outside the UI model, presenter and replicated document graphs.
  void SetPublicationDiagnostics(
      std::function<void(std::vector<std::uint8_t> const&)> capture,
      std::function<void(std::vector<std::uint8_t>&)> fault = {});
  bool ApplyPublication(void* presentation_host);
  EditorUi const* Mirror() const;
  std::string PrivateInvitation()const;
  bool CaptureLocal(std::vector<std::uint8_t>& bytes,std::filesystem::path* file=nullptr);
  ModelObjectProxy& Proxy();
 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}
