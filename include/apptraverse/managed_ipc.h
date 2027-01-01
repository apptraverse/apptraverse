#ifndef APPTRAVERSE_MANAGED_IPC_H_
#define APPTRAVERSE_MANAGED_IPC_H_

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "apptraverse/connection_runtime.h"

namespace apptraverse::managed {

inline constexpr std::size_t kUidSize = 36;
inline constexpr std::size_t kMaxState = 32 * 1024 * 1024;
inline constexpr std::size_t kMaxPacket = 1024 * 1024;
inline constexpr std::size_t kMaxFrame = 40 * 1024 * 1024;
inline constexpr std::size_t kMaxOutputRecords = 64;

enum class Operation : char { Initialize = 'I', Deliver = 'D', AetherEvent = 'E', Tick = 'T', Stop = 'Q' };
using InboxRules = std::map<std::string, std::vector<std::string>>;
enum class AetherMethod {
  Parent, Balance, QueueLimit, TimeLimit, Activity, Connections, Messages,
  CreateGroup, AddToGroup, RemoveFromGroup, Groups, Group, Access,
  Inbox, Allow, Clear
};
struct AetherRequest {
  std::uint64_t id;
  AetherMethod method;
  std::string target;
  std::string source;
  std::int32_t limit{};
  std::string channel;
};
struct AetherEvent {
  std::uint64_t id{}; // zero for an unsolicited event
  std::string actor;
  std::string name;
  std::string result;
};
enum class ReadResult { Command, End, Invalid };

struct Packet {
  std::string uid;
  std::vector<std::uint8_t> bytes;
};

struct Command {
  Operation operation{};
  Packet data;
  std::string channel;
  AetherEvent event;
};

bool ValidUid(std::string_view uid);
ReadResult ReadCommand(std::FILE& input, Command& command);
// State-IPC placements confirm every R/C after the host's durable commit.
// Ordinals start at one and identify exchanges within this placement.
bool ReadCommit(std::FILE& input, std::uint64_t expected_revision);
bool WriteCheckpoint(std::FILE& output, bool ready,
                     std::vector<std::uint8_t> const& state,
                     std::vector<Packet> const& packets);

// A channel carries the host's source UID on ingress and a destination UID
// on egress. The host binds the worker identity outside this adapter.
class IpcChannel {
 public:
  using Completion = std::function<void(bool)>;

  // One host command is submitted at a time. The completion runs on the
  // model worker after the receiver returns. A null packet still takes a turn.
  bool Submit(std::optional<Packet> packet, Completion completion);
  std::vector<Packet> TakeOutput();

 private:
  friend class IpcTransport;
  friend class IpcMultiplexer;
  struct OutputBudget {
    bool Reserve(std::size_t bytes);
    void Release(std::size_t records, std::size_t bytes);
    std::mutex mutex;
    std::size_t records{};
    std::size_t bytes{};
  };
  std::shared_ptr<OutputBudget> budget_;
  struct Work {
    std::optional<Packet> packet;
    Completion completion;
  };

  std::optional<Work> TakeInput();
  bool Send(std::string const& destination, std::vector<std::uint8_t> const& bytes);

  std::mutex mutex_;
  std::optional<Work> input_;
  std::vector<Packet> output_;
  std::size_t output_bytes_{};
};

// Services the existing IByteLink receiver on the model worker and supplies
// unknown peer availability. No Æthernet SDK or identity storage is required.
ConnectionAdapters MakeIpcAdapters(std::string endpoint, std::shared_ptr<IpcChannel> channel);

// One multiplexer per worker, used on its IPC thread. The empty channel is
// the service identity assigned in I. All other keys are stable room UUIDs.
enum class BindingStatus { Pending, Ready, Denied };

class IpcMultiplexer {
 public:
  ReadResult Read(std::FILE& input, Command& command);
  std::shared_ptr<IpcChannel> Open(std::string const& key);
  std::string Endpoint(std::string const& key) const;
  ConnectionAdapters Adapters(std::string const& key);
  BindingStatus Status(std::string const& key) const;
  // Returns true only when the host confirms this exact membership.
  bool SetRoom(std::string const& key, std::vector<std::string> peers, InboxRules rules);
  // The host resolves the channel to its own authenticated client. A request
  // ID belongs to the worker and must be unique until its response arrives.
  bool Request(AetherRequest const& request);
  // Called on a service delivery. Pending, rejected and verified respectively.
  std::optional<std::string> Account(std::string const& peer, std::string const& code);
  bool WriteCheckpoint(std::FILE& output, bool ready, std::vector<std::uint8_t> const& state);

 private:
  struct Binding {
    std::shared_ptr<IpcChannel> channel = std::make_shared<IpcChannel>();
    std::string endpoint;
    std::vector<std::string> peers;
    InboxRules rules;
    BindingStatus status = BindingStatus::Pending;
  };
  std::shared_ptr<IpcChannel::OutputBudget> output_budget_ =
      std::make_shared<IpcChannel::OutputBudget>();
  std::map<std::string, Binding> bindings_;
  std::map<std::uint64_t, Packet> requests_;
  std::string account_peer_;
  std::string account_code_;
  std::optional<std::string> profile_;
  std::string service_peer_;
  bool initialized_{};
  bool outstanding_{};
};

}  // namespace apptraverse::managed

#endif  // APPTRAVERSE_MANAGED_IPC_H_
