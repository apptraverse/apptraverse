#include "apptraverse/managed_ipc.h"

#include <array>
#include <utility>

namespace apptraverse::managed {
namespace {

constexpr std::size_t kCheckpointHeader = 1 + sizeof(std::uint32_t);
constexpr std::size_t kPacketHeader = kUidSize + sizeof(std::uint32_t);
constexpr std::size_t kMaxOutputBytes = kMaxFrame - kCheckpointHeader - kMaxState;

bool Read(std::FILE& input, void* data, std::size_t size) {
  return size == 0 || std::fread(data, 1, size, &input) == size;
}

bool Write(std::FILE& output, void const* data, std::size_t size) {
  return size == 0 || std::fwrite(data, 1, size, &output) == size;
}

std::uint32_t DecodeSize(std::array<std::uint8_t, 4> const& encoded) {
  return std::uint32_t{encoded[0]} | (std::uint32_t{encoded[1]} << 8) |
         (std::uint32_t{encoded[2]} << 16) | (std::uint32_t{encoded[3]} << 24);
}

bool WriteSize(std::FILE& output, std::size_t size) {
  std::array const encoded{static_cast<std::uint8_t>(size),
                           static_cast<std::uint8_t>(size >> 8),
                           static_cast<std::uint8_t>(size >> 16),
                           static_cast<std::uint8_t>(size >> 24)};
  return Write(output, encoded.data(), encoded.size());
}

bool ValidPacket(std::string_view uid, std::size_t size) {
  return ValidUid(uid) && size != 0 && size <= kMaxPacket;
}

class UnknownPresence final : public IPresenceSource {
 public:
  void Service(ConnectionTime) override {}
  void NetworkChanged(NetworkObservation) override {}
  void Watch(PresenceTarget) override {}
  void Unwatch(PresenceTarget const&) override {}
  std::vector<PresenceReading> Observations() const override { return {}; }
};

}  // namespace

bool ValidUid(std::string_view uid) {
  if (uid.size() != kUidSize) return false;
  bool nonzero = false;
  for (std::size_t i = 0; i < uid.size(); ++i) {
    auto const c = uid[i];
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (c != '-') return false;
    } else {
      if ((c < '0' || c > '9') && (c < 'a' || c > 'f')) return false;
      nonzero |= c != '0';
    }
  }
  return nonzero;
}

ReadResult ReadCommand(std::FILE& input, Command& command) {
  std::array<std::uint8_t, 4> encoded{};
  auto const count = std::fread(encoded.data(), 1, encoded.size(), &input);
  if (count == 0 && std::feof(&input) && !std::ferror(&input)) return ReadResult::End;
  if (count != encoded.size()) return ReadResult::Invalid;
  auto const size = DecodeSize(encoded);
  if (size == 0 || size > kMaxFrame) return ReadResult::Invalid;

  char type{};
  if (!Read(input, &type, 1)) return ReadResult::Invalid;
  Command candidate{static_cast<Operation>(type), {}};
  switch (candidate.operation) {
    case Operation::Initialize:
    case Operation::Deliver: {
      if (size < 1 + kUidSize) return ReadResult::Invalid;
      auto const payload_size = size - 1 - kUidSize;
      bool const initializing = candidate.operation == Operation::Initialize;
      if (initializing ? payload_size > kMaxState
                       : payload_size == 0 || payload_size > kMaxPacket) return ReadResult::Invalid;
      candidate.data.uid.resize(kUidSize);
      if (!Read(input, candidate.data.uid.data(), kUidSize) ||
          !ValidUid(candidate.data.uid)) return ReadResult::Invalid;
      candidate.data.bytes.resize(payload_size);
      if (!Read(input, candidate.data.bytes.data(), payload_size)) return ReadResult::Invalid;
      break;
    }
    case Operation::Tick:
    case Operation::Stop:
      if (size != 1) return ReadResult::Invalid;
      break;
    default:
      return ReadResult::Invalid;
  }
  command = std::move(candidate);
  return ReadResult::Command;
}

bool ReadCommit(std::FILE& input, std::uint64_t expected_revision) {
  std::array<std::uint8_t, 4> size{};
  std::array<std::uint8_t, 9> receipt{};
  if (expected_revision == 0 || !Read(input, size.data(), size.size()) ||
      DecodeSize(size) != receipt.size() || !Read(input, receipt.data(), receipt.size()) ||
      receipt.front() != 'A') {
    return false;
  }
  for (std::size_t index = 1; index < receipt.size(); ++index) {
    if (receipt[index] != static_cast<std::uint8_t>(expected_revision)) return false;
    expected_revision >>= 8;
  }
  return true;
}

bool WriteCheckpoint(std::FILE& output, bool ready,
                     std::vector<std::uint8_t> const& state,
                     std::vector<Packet> const& packets) {
  if (state.size() > kMaxState || packets.size() > kMaxOutputRecords ||
      (ready && !packets.empty())) return false;
  std::size_t size = kCheckpointHeader + state.size();
  for (auto const& packet : packets) {
    if (!ValidPacket(packet.uid, packet.bytes.size())) return false;
    size += kPacketHeader + packet.bytes.size();
    if (size > kMaxFrame) return false;
  }
  char const type = ready ? 'R' : 'C';
  if (!WriteSize(output, size) || !Write(output, &type, 1) ||
      !WriteSize(output, state.size()) || !Write(output, state.data(), state.size()))
    return false;
  for (auto const& packet : packets) {
    if (!Write(output, packet.uid.data(), packet.uid.size()) ||
        !WriteSize(output, packet.bytes.size()) ||
        !Write(output, packet.bytes.data(), packet.bytes.size())) return false;
  }
  return std::fflush(&output) == 0;
}

bool IpcChannel::Submit(std::optional<Packet> packet, Completion completion) {
  if (!completion || (packet && !ValidPacket(packet->uid, packet->bytes.size()))) return false;
  std::lock_guard lock{mutex_};
  if (input_) return false;
  input_.emplace(Work{std::move(packet), std::move(completion)});
  return true;
}

std::vector<Packet> IpcChannel::TakeOutput() {
  std::lock_guard lock{mutex_};
  output_bytes_ = 0;
  return std::exchange(output_, {});
}

std::optional<IpcChannel::Work> IpcChannel::TakeInput() {
  std::lock_guard lock{mutex_};
  return std::exchange(input_, std::nullopt);
}

bool IpcChannel::Send(std::string const& destination,
                      std::vector<std::uint8_t> const& bytes) {
  if (!ValidPacket(destination, bytes.size())) return false;
  std::lock_guard lock{mutex_};
  auto const size = kPacketHeader + bytes.size();
  if (output_.size() >= kMaxOutputRecords || size > kMaxOutputBytes - output_bytes_) return false;
  output_.push_back({destination, bytes});
  output_bytes_ += size;
  return true;
}

class IpcTransport final : public IConnectionTransport {
 public:
  IpcTransport(std::string endpoint, std::shared_ptr<IpcChannel> channel)
      : endpoint_{std::move(endpoint)}, channel_{std::move(channel)} {}

  void SetReceiver(Receiver receiver) override { receiver_ = std::move(receiver); }
  bool Send(std::string const& destination, std::vector<std::uint8_t> const& bytes) override {
    return channel_->Send(destination, bytes);
  }
  LinkAvailability Availability(std::string const&) const override { return LinkAvailability::Unknown; }

  void Service(ConnectionTime) override {
    auto work = channel_->TakeInput();
    if (!work) return;
    if (work->packet && !receiver_) {
      work->completion(false);
      return;
    }
    if (work->packet) receiver_(work->packet->uid, work->packet->bytes);
    work->completion(true);
  }

  void NetworkChanged(NetworkObservation) override {}
  bool Ready() const override { return true; }
  TransportPhase Phase() const override { return TransportPhase::Connected; }
  std::string const& EndpointId() const override { return endpoint_; }
  std::string Name() const override { return "managed-ipc"; }
  bool WatchPeer(std::string const& uid) override { return ValidUid(uid); }

 private:
  std::string endpoint_;
  std::shared_ptr<IpcChannel> channel_;
  Receiver receiver_;
};

ConnectionAdapters MakeIpcAdapters(std::string endpoint, std::shared_ptr<IpcChannel> channel) {
  if (!ValidUid(endpoint) || !channel) return {};
  return {std::make_unique<IpcTransport>(std::move(endpoint), std::move(channel)),
          std::make_unique<UnknownPresence>()};
}

}  // namespace apptraverse::managed
