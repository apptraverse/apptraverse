#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <map>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string_view>

#include "apptraverse/connection_runtime.h"
namespace ae { class Client; }
namespace apptraverse {
// A worker-affine SDK identity/connection, shared by data and/or presence
// adapters. A presence-only connection can accompany an unrelated router link.
// A nonzero loopback port replaces bootstrap endpoints for a
// dedicated test profile before selecting or registering the client.
class AetherConnection;
// Trusted host adapters only. The borrowed client belongs to the connection
// and may only be accessed on its service thread.
ae::Client* NativeAetherClient(AetherConnection&);
enum class AetherStreamRouting { Automatic, CloudRelay };
struct AetherLoopbackRegistration {
  std::uint16_t port{};
  std::optional<std::array<std::uint8_t, 32>> signing_key;
};
std::shared_ptr<AetherConnection> OpenAetherConnection(
    std::filesystem::path profile, std::string client_name,
    std::string telemetry_keeper_uid = {}, bool telemetry_owner = true,
    bool connect_client = true,
    std::shared_ptr<std::atomic<bool>> network_requested = {},
    std::string registration_parent_uid = {},
    std::function<bool(std::string const&)> allow_peer = {},
    AetherStreamRouting routing = AetherStreamRouting::Automatic,
    AetherLoopbackRegistration loopback = {});
#if defined(APPTRAVERSE_LOCAL_AETHER_IDENTITY)
// Reopen only the assigned identity. Missing or ambiguous profiles fail closed.
std::shared_ptr<AetherConnection> OpenExistingAetherConnection(
    std::filesystem::path profile, std::string_view expected_uid,
    AetherStreamRouting routing = AetherStreamRouting::Automatic);
#endif
#if defined(APPTRAVERSE_SERVICE_GATEWAY)
// Open with connect_client=false, no network_requested and an explicit parent.
// Use one connection for enrollment and a fresh one for the verified session.
std::optional<std::string> PrepareAetherRegistration(AetherConnection&);
void CancelAetherRegistration(AetherConnection&);
bool CommitAetherRegistration(AetherConnection&, std::chrono::system_clock::time_point expiry);
// For matching the operator's ACTIVE subject. Does not enable the data path.
std::optional<std::string> AetherRegistrationUid(AetherConnection const&);
std::optional<std::string> AetherRegistrationUid(AetherConnection const&);
bool SelectExistingAetherClient(AetherConnection&, std::string_view expected_uid);
using AetherWorkMap = std::map<std::uint16_t, std::string>;
// Supply trusted, complete WSS URIs. Drive Service on the same thread until
// completion. No application link is exposed before success.
bool CheckAetherWorkParents(AetherConnection&, AetherWorkMap const&,
                            std::function<void(bool)> completion);
#endif
std::unique_ptr<IConnectionTransport> MakeAetherTransport(
    std::shared_ptr<AetherConnection>);
// Infrastructure services use the original link to avoid recursive mailboxes.
std::unique_ptr<IConnectionTransport> MakeDirectAetherTransport(
    std::shared_ptr<AetherConnection>);
// Use native cloud messages for the service channel and streams for room data.
std::unique_ptr<IConnectionTransport> MakeAetherServiceTransport(
    std::shared_ptr<AetherConnection>);
// One outstanding native cloud message per connection, without P2P stream framing.
// Completion reports the local write, not a delivery receipt.
bool SendAetherServiceMessage(AetherConnection&, std::string_view destination,
                              std::string_view payload, std::function<void(bool)> completion);
std::unique_ptr<IPresenceSource> MakeAetherPresence(
    std::shared_ptr<AetherConnection>);
ConnectionAdapters MakeAetherConnectionAdapters(
    std::filesystem::path profile, std::string client_name,
    std::string telemetry_keeper_uid = {}, bool telemetry_owner = true,
    bool connect_client = true,
    std::shared_ptr<std::atomic<bool>> network_requested = {},
    std::string registration_parent_uid = {},
    AetherStreamRouting routing = AetherStreamRouting::Automatic);
}  // namespace apptraverse
