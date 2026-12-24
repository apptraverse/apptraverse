#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>

#include "apptraverse/connection_runtime.h"
namespace apptraverse {
// A worker-affine SDK identity/connection, shared by data and/or presence
// adapters. A presence-only connection can accompany an unrelated router link.
// A nonzero loopback port replaces bootstrap endpoints for a
// dedicated test profile before selecting or registering the client.
class AetherConnection;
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
std::unique_ptr<IConnectionTransport> MakeAetherTransport(
    std::shared_ptr<AetherConnection>);
// Infrastructure services use the original link to avoid recursive mailboxes.
std::unique_ptr<IConnectionTransport> MakeDirectAetherTransport(
    std::shared_ptr<AetherConnection>);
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
