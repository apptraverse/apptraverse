#include "apptraverse/managed_ipc.h"

#include <array>
#include <algorithm>
#include <set>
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
  Command candidate{static_cast<Operation>(type), {}, {}};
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

namespace {
constexpr std::size_t kMaxChannels = 64;
constexpr std::size_t kMaxPeers = 64;
constexpr std::size_t kMaxCode = 4096;
constexpr std::size_t kMaxProfile = 256;
const std::string kServiceKey(kUidSize, '0');

// Consume exactly one bounded host frame. Do not read into the next exchange
// when a truncated control record declares more peers than it contains.
class Control {
 public:
  explicit Control(std::FILE& file) : file_(file) {}
  bool Begin() {
    std::array<std::uint8_t, 4> size{};
    if (!managed::Read(file_, size.data(), size.size())) return false;
    remaining_ = DecodeSize(size);
    return remaining_ <= kMaxFrame && Byte() == 'B';
  }
  int Byte() {
    if (!remaining_) return -1;
    --remaining_;
    return std::fgetc(&file_);
  }
  bool String(std::string& value, std::size_t size) {
    if (remaining_ < size) return false;
    remaining_ -= size;
    value.resize(size);
    return managed::Read(file_, value.data(), size);
  }
  bool Packet(std::vector<std::uint8_t>& value) {
    if (!remaining_ || remaining_ > kMaxPacket) return false;
    value.resize(remaining_);
    remaining_ = 0;
    return managed::Read(file_, value.data(), value.size());
  }
  bool Done() const { return remaining_ == 0; }

 private:
  std::FILE& file_;
  std::size_t remaining_{};
};
}  // namespace

std::shared_ptr<IpcChannel> IpcMultiplexer::Open(std::string const& key) {
  if (!initialized_ || (!key.empty() && !ValidUid(key))) return {};
  if (!bindings_.contains(key) && bindings_.size() > kMaxChannels) return {};
  return bindings_[key].channel;
}

std::string IpcMultiplexer::Endpoint(std::string const& key) const {
  auto const it = bindings_.find(key);
  return it == bindings_.end() ? std::string{} : it->second.endpoint;
}

ConnectionAdapters IpcMultiplexer::Adapters(std::string const& key) {
  return MakeIpcAdapters(Endpoint(key), Open(key));
}

BindingStatus IpcMultiplexer::Status(std::string const& key) const {
  auto const it = bindings_.find(key);
  return it == bindings_.end() ? BindingStatus::Pending : it->second.status;
}

bool IpcMultiplexer::SetPeers(std::string const& key, std::vector<std::string> peers) {
  if (key.empty() || peers.size() > kMaxPeers ||
      !std::all_of(peers.begin(), peers.end(), ValidUid) || !Open(key)) return false;
  std::sort(peers.begin(), peers.end());
  if (std::adjacent_find(peers.begin(), peers.end()) != peers.end()) return false;
  auto& binding = bindings_.at(key);
  if (binding.peers != peers) {
    binding.peers = std::move(peers);
    binding.status = BindingStatus::Pending;
  }
  return binding.status == BindingStatus::Ready;
}

std::optional<std::string> IpcMultiplexer::Account(std::string const& peer,
                                                    std::string const& code) {
  if (!outstanding_ || code.empty() || code.size() > kMaxCode) return std::string{};
  if (account_peer_ == peer && account_code_ == code) {
    if (!profile_) return std::nullopt;
    account_peer_.clear();
    account_code_.clear();
    return std::exchange(profile_, std::nullopt);
  }
  if (peer != service_peer_ || !account_peer_.empty()) return std::string{};
  account_peer_ = peer;
  account_code_ = code;
  service_peer_.clear();
  return std::nullopt;
}

ReadResult IpcMultiplexer::Read(std::FILE& input, Command& command) {
  if (outstanding_) return ReadResult::Invalid;
  if (!initialized_) {
    auto const result = ReadCommand(input, command);
    if (result != ReadResult::Command) return result;
    if (command.operation != Operation::Initialize) return ReadResult::Invalid;
    initialized_ = outstanding_ = true;
    auto& root = bindings_[""];
    root.endpoint = command.data.uid;
    root.status = BindingStatus::Ready;
    return result;
  }
  Control frame{input};
  if (!frame.Begin()) return ReadResult::Invalid;
  auto const count = frame.Byte();
  if (count < 0 || static_cast<std::size_t>(count) != bindings_.size() - 1)
    return ReadResult::Invalid;
  std::set<std::string> keys;
  std::set<std::string> identities{Endpoint("")};
  for (int i = 0; i < count; ++i) {
    std::string key, endpoint;
    if (!frame.String(key, kUidSize) || key.empty() || !bindings_.contains(key) ||
        !keys.insert(key).second || !frame.String(endpoint, kUidSize))
      return ReadResult::Invalid;
    auto& binding = bindings_.at(key);
    if (endpoint == kServiceKey) endpoint.clear();
    if ((!binding.endpoint.empty() && endpoint != binding.endpoint) ||
        (!endpoint.empty() && (!ValidUid(endpoint) || !identities.insert(endpoint).second)))
      return ReadResult::Invalid;
    binding.endpoint = std::move(endpoint);
    switch (frame.Byte()) {
      case 'P': binding.status = BindingStatus::Pending; break;
      case 'D': binding.status = BindingStatus::Denied; break;
      case 'R':
        if (binding.endpoint.empty()) return ReadResult::Invalid;
        binding.status = BindingStatus::Ready;
        break;
      default: return ReadResult::Invalid;
    }
  }
  auto const account = frame.Byte();
  if (account != (!account_peer_.empty() && !profile_)) return ReadResult::Invalid;
  if (account) {
    auto const lo = frame.Byte();
    auto const hi = frame.Byte();
    if (lo < 0 || hi < 0) return ReadResult::Invalid;
    auto const length = static_cast<std::size_t>(lo + hi * 256);
    if (length > kMaxProfile || !frame.String(profile_.emplace(), length))
      return ReadResult::Invalid;
  }
  Command next;
  next.operation = static_cast<Operation>(frame.Byte());
  service_peer_.clear();
  if (next.operation == Operation::Deliver) {
    if (!frame.String(next.channel, kUidSize)) return ReadResult::Invalid;
    if (next.channel == kServiceKey) next.channel.clear();
    if (Endpoint(next.channel).empty() || !frame.String(next.data.uid, kUidSize) ||
        !ValidUid(next.data.uid) || !frame.Packet(next.data.bytes))
      return ReadResult::Invalid;
    if (next.channel.empty()) service_peer_ = next.data.uid;
  } else if (next.operation != Operation::Tick && next.operation != Operation::Stop) {
    return ReadResult::Invalid;
  }
  if (!frame.Done()) return ReadResult::Invalid;
  outstanding_ = true;
  command = std::move(next);
  return ReadResult::Command;
}

bool IpcMultiplexer::WriteCheckpoint(std::FILE& output, bool ready,
                                     std::vector<std::uint8_t> const& state) {
  if (!outstanding_ || state.size() > kMaxState) return false;
  std::size_t size = kCheckpointHeader + state.size() + 2;
  bool const account = !account_peer_.empty() && !profile_;
  if (account) size += kUidSize + 4 + account_code_.size();
  std::vector<std::pair<std::string, Packet>> outgoing;
  for (auto& [key, binding] : bindings_) {
    if (!key.empty()) size += kUidSize + 1 + binding.peers.size() * kUidSize;
    if (ready) continue;
    for (auto& packet : binding.channel->TakeOutput()) {
      size += kUidSize + kPacketHeader + packet.bytes.size();
      outgoing.emplace_back(key, std::move(packet));
    }
  }
  if (size > kMaxFrame || outgoing.size() > kMaxOutputRecords ||
      !WriteSize(output, size) || std::fputc(ready ? 'M' : 'N', &output) == EOF ||
      !WriteSize(output, state.size()) || !Write(output, state.data(), state.size()) ||
      std::fputc(static_cast<int>(bindings_.size() - 1), &output) == EOF) return false;
  for (auto const& [key, binding] : bindings_) {
    if (key.empty()) continue;
    if (!Write(output, key.data(), kUidSize) ||
        std::fputc(static_cast<int>(binding.peers.size()), &output) == EOF) return false;
    for (auto const& peer : binding.peers)
      if (!Write(output, peer.data(), kUidSize)) return false;
  }
  if (std::fputc(account, &output) == EOF) return false;
  if (account && (!Write(output, account_peer_.data(), kUidSize) ||
                  !WriteSize(output, account_code_.size()) ||
                  !Write(output, account_code_.data(), account_code_.size()))) return false;
  for (auto const& [key, packet] : outgoing) {
    auto const& route = key.empty() ? kServiceKey : key;
    if (!Write(output, route.data(), kUidSize) || !Write(output, packet.uid.data(), kUidSize) ||
        !WriteSize(output, packet.bytes.size()) ||
        !Write(output, packet.bytes.data(), packet.bytes.size())) return false;
  }
  outstanding_ = false;
  return std::fflush(&output) == 0;
}

}  // namespace apptraverse::managed
