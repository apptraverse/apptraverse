#include "editor_mailbox.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>
#include <utility>

#include "aether-miscpp/serialization/binary_archive.h"
#include "apptraverse/shared_sync.h"
#include "../update_lab/wire.h"

namespace apptraverse::example::shared_editor {
namespace {
constexpr std::uint64_t kRetry = 1000000;
enum class Operation : std::uint8_t {
  Register = 1, Put, Poll, Relay, Receipt, Stored, Delivered, Rejected
};
struct Key {
  ae::ObjId document, packet;
  std::string sender, recipient;
  std::uint8_t kind{};
  AE_REFLECT_MEMBERS(document, packet, sender, recipient, kind)
  auto Tuple() const { return std::tie(document, packet, sender, recipient, kind); }
  bool operator==(Key const&) const = default;
  bool operator<(Key const& other) const { return Tuple() < other.Tuple(); }
};
struct Envelope {
  std::uint32_t protocol{0x454d4231};
  Operation operation{Operation::Put};
  std::string app_id{kEditorMailboxAppId}, host;
  Key key;
  std::vector<std::string> members;
  std::vector<std::uint8_t> payload;
  AE_REFLECT_MEMBERS(protocol, operation, app_id, host, key, members, payload)
};
bool Encode(Envelope const& value, std::vector<std::uint8_t>& bytes) {
  ae::seri::BinaryVectorBuffer buffer{bytes};
  ae::seri::BinaryArchive archive{buffer};
  return archive.Save(value).IsOk();
}
bool Decode(std::vector<std::uint8_t> const& bytes, Envelope& value) {
  auto copy = bytes;
  ae::seri::BinaryVectorBuffer buffer{copy};
  ae::seri::BinaryArchive archive{buffer};
  return archive.Load(value).IsOk() &&
      archive.buffer().read_position() == copy.size() &&
      value.protocol == 0x454d4231 && value.operation >= Operation::Register &&
      value.operation <= Operation::Rejected && !value.app_id.empty();
}
bool SendEnvelope(IByteLink& transport, std::string const& destination, Envelope const& value) {
  std::vector<std::uint8_t> bytes;
  return Encode(value, bytes) && transport.Send(destination, bytes);
}
}  // namespace

struct EditorMailboxClient::Impl {
  IByteLink& direct;
  IByteLink& transport;
  std::string uid, service, app_id, host;
  std::vector<std::string> members;
  ae::ObjId document;
  ApplyDelivery apply;
  std::function<void()> changed;
  Receiver receiver;
  std::uint64_t now{}, next_poll{}, next_register{};
  std::set<Key> stored, delivered;
  Impl(IByteLink& ordinary, IByteLink& native, std::string local,
       std::string remote, ApplyDelivery accept, std::function<void()> callback,
       std::string app)
      : direct{ordinary}, transport{native}, uid{std::move(local)},
        service{std::move(remote)}, app_id{std::move(app)},
        apply{std::move(accept)}, changed{std::move(callback)} {
    direct.SetReceiver([this](auto const& source, auto const& bytes) {
      if (receiver) receiver(source, bytes);
    });
  }
  ~Impl() { direct.SetReceiver({}); }
  bool OnBytes(std::string const& source, std::vector<std::uint8_t> const& bytes) {
    Envelope frame;
    if (!Decode(bytes, frame)) return false;
    if (source != service || frame.app_id != app_id || frame.key.document != document) return true;
    if (frame.operation == Operation::Stored || frame.operation == Operation::Delivered) {
      if (frame.key.sender != uid) return true;
      bool updated = stored.insert(frame.key).second;
      if (frame.operation == Operation::Delivered)
        updated = delivered.insert(frame.key).second || updated;
      if (updated && changed) changed();
    } else if (frame.operation == Operation::Relay) {
      if (frame.key.recipient != uid || !receiver || !apply) return true;
      SharedSyncMessage message;
      if (!DeserializeSharedSyncMessage(frame.payload, message) ||
          message.node_id != document || message.packet_id != frame.key.packet ||
          static_cast<std::uint8_t>(message.kind) != frame.key.kind) return true;
      if (apply(frame.key.sender, frame.payload, receiver)) {
        Envelope receipt; receipt.operation = Operation::Receipt;
        receipt.app_id = app_id; receipt.key = frame.key;
        (void)SendEnvelope(transport, service, receipt);
      }
    }
    return true;
  }
};
EditorMailboxClient::EditorMailboxClient(IByteLink& direct, IByteLink& transport,
    std::string uid, std::string service, ApplyDelivery apply,
    std::function<void()> changed, std::string app_id)
    : impl_{std::make_unique<Impl>(direct, transport, std::move(uid),
          std::move(service), std::move(apply), std::move(changed), std::move(app_id))} {}
EditorMailboxClient::~EditorMailboxClient() = default;
void EditorMailboxClient::SetReceiver(Receiver receiver) { impl_->receiver = std::move(receiver); }
bool EditorMailboxClient::Send(std::string const& destination,
                              std::vector<std::uint8_t> const& bytes) {
  bool const direct = impl_->direct.Send(destination, bytes);
  SharedSyncMessage message;
  if (!DeserializeSharedSyncMessage(bytes, message) ||
      message.node_id != impl_->document) return direct;
  Envelope frame; frame.operation = Operation::Put; frame.app_id = impl_->app_id;
  frame.key = {message.node_id, message.packet_id, impl_->uid, destination,
                static_cast<std::uint8_t>(message.kind)};
  frame.payload = bytes;
  bool const queued = SendEnvelope(impl_->transport, impl_->service, frame);
  return direct || queued;
}
LinkAvailability EditorMailboxClient::Availability(std::string const&) const {
  return LinkAvailability::Unknown;
}
void EditorMailboxClient::SetScope(ae::ObjId document, std::string host,
                                  std::vector<std::string> members) {
  std::sort(members.begin(), members.end());
  members.erase(std::unique(members.begin(), members.end()), members.end());
  if (impl_->document != document || impl_->host != host || impl_->members != members) {
    impl_->document = document; impl_->host = std::move(host);
    impl_->members = std::move(members); impl_->next_register = impl_->next_poll = 0;
  }
}
bool EditorMailboxClient::OnBytes(std::string const& source,
                                 std::vector<std::uint8_t> const& bytes) {
  return impl_->OnBytes(source, bytes);
}
void EditorMailboxClient::Service(std::uint64_t now) {
  impl_->now = now;
  if (!impl_->document.is_valid()) return;
  if (impl_->host == impl_->uid && now >= impl_->next_register) {
    Envelope frame; frame.operation = Operation::Register; frame.app_id = impl_->app_id;
    frame.key.document = impl_->document; frame.host = impl_->host;
    frame.members = impl_->members;
    if (SendEnvelope(impl_->transport, impl_->service, frame)) impl_->next_register = now + kRetry;
  }
  if (now >= impl_->next_poll) {
    Envelope frame; frame.operation = Operation::Poll; frame.app_id = impl_->app_id;
    frame.key.document = impl_->document;
    if (SendEnvelope(impl_->transport, impl_->service, frame)) impl_->next_poll = now + kRetry;
  }
}
MailboxStats EditorMailboxClient::Stats() const {
  MailboxStats result;
  for (auto const& key : impl_->stored)
    if (key.kind != static_cast<std::uint8_t>(SharedSyncKind::Ack)) ++result.stored;
  for (auto const& key : impl_->delivered)
    if (key.kind != static_cast<std::uint8_t>(SharedSyncKind::Ack)) ++result.delivered;
  result.pending = result.stored - result.delivered;
  return result;
}
}  // namespace apptraverse::example::shared_editor
