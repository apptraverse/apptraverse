#pragma once
#include <filesystem>

#include "counter.h"
#include "apptraverse/connection_runtime.h"
#include "apptraverse/shared_sync.h"

namespace guest_counter {
using Bytes = std::vector<std::uint8_t>;

inline constexpr char kProtocol[] = "GC2 ";

bool ValidUid(std::string_view text);
std::unique_ptr<IConnectionTransport> Relay(std::filesystem::path const& path,
                                            std::string const& parent);
bool BindSupply(SharedSyncRuntime& sync, Application& app, ae::RamDomainStorage const& backing);
void ConfigureRoom(SharedSyncRuntime& sync, std::string const& host);
void ServiceRoom(SharedSyncRuntime& sync, SharedNode& room, std::uint64_t time,
                 std::uint64_t& next_progress);
}
