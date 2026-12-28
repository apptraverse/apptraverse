#pragma once
#include "network.h"
#include <span>

namespace note {
using update_lab::Bytes;
using update_lab::Frame;
namespace fs = std::filesystem;

constexpr unsigned protocol = 0x534e0001;
constexpr unsigned text_limit = 8192;
constexpr unsigned artifact_chunk = 48 * 1024;
enum Command : unsigned {
  Register = 10, Login, Sync, Profile, RecordInstall, Dashboard, CreateApp,
  Grant, PublishBegin, PublishChunk, PublishFinish, Promote, Latest, Download,
  DiagnosticsSummary, DiagnosticsDetails, DeclareTelemetryBuild,
  DebugBegin = 30, DebugChunk, DebugFinish, DebugList, DebugRead,
  DistributionBegin = 40, DistributionChunk, DistributionCommit, DistributionSelect, DistributionManifest,
  ManagedDistributionBegin = 45, ManagedDistributionChunk, ManagedDistributionCommit, DistributionDiscover,
  DistributionBetaCredits = 49, DistributionHostingStats,
  HostingDeploy = 51, HostingDeploymentStatus,
  EditorDocument = 70, EditorInvite, EditorClaim, EditorAdmission, AccountIdentity,
  GoogleChallenge = 75, GoogleFinish,
  GooglePublicConfig = 77, GoogleConfigure, GoogleStatus,
  GoogleDisable = 81, RegistrationConfigure, RegistrationStatus, RegistrationReset,
  RegistrationPublicConfig, EditorWakeGrant = 86,
  ProviderGrant = 87, ProviderPublicKey,
  Reply = 90, Error,
  SpaceCreate = 100, SpaceList, SpaceAccess, SpaceBegin, SpaceChunk, SpaceCommit,
  SpaceReleases, SpaceManifest, SpaceDownload, SpaceLink, SpaceUnlink, SpacePublic,
  SpaceStats, SpaceGrants
};

class Writer {
 public:
  void Number(std::uint64_t value);
  void Blob(std::span<std::uint8_t const> value);
  void Text(std::string_view value);
  Bytes bytes;
};
class Reader {
 public:
  explicit Reader(std::span<std::uint8_t const> bytes) : remaining_{bytes} {}
  std::uint64_t Number();
  Bytes Blob(std::size_t max);
  std::string Text(std::size_t max);
  bool Done() const { return valid_ && remaining_.empty(); }

 private:
  std::span<std::uint8_t const> remaining_;
  bool valid_{true};
};

bool Identifier(std::string_view value);
bool Utf8(std::string_view value);
std::string Merge(std::string_view base, std::string_view local, std::string_view remote);
}
