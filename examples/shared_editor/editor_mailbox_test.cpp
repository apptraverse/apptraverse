#include "editor_mailbox.h"
#include "editor_model.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <set>

#include "apptraverse/memory_link.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/shared_sync.h"
#include "apptraverse/single_file_user_storage.h"

using namespace apptraverse;
using namespace apptraverse::example::shared_editor;
namespace {
#define CHECK(condition)                                                     \
  do {                                                                       \
    if (!(condition)) {                                                      \
      std::cerr << "CHECK failed: " #condition << " line " << __LINE__ << '\n'; \
      std::exit(1);                                                          \
    }                                                                        \
  } while (false)

class OfflineDirect final : public IByteLink {
 public:
  void SetReceiver(Receiver receiver) override { receiver_ = std::move(receiver); }
  bool Send(std::string const&, std::vector<std::uint8_t> const&) override { return false; }
  LinkAvailability Availability(std::string const&) const override {
    return LinkAvailability::Offline;
  }
 private:
  Receiver receiver_;
};

struct Temporary {
  std::filesystem::path path;
  Temporary() {
    auto base = std::filesystem::absolute(std::filesystem::temp_directory_path());
    path = base / ("apptraverse-editor-mailbox-test-" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(path.is_absolute() && std::filesystem::equivalent(path.parent_path(), base));
    CHECK(!std::filesystem::exists(path));
  }
  ~Temporary() {
    auto base = std::filesystem::absolute(std::filesystem::temp_directory_path());
    CHECK(path.is_absolute() && std::filesystem::equivalent(path.parent_path(), base));
    CHECK(path.filename().string().starts_with("apptraverse-editor-mailbox-test-"));
    std::filesystem::remove_all(path);
  }
};
void Drain(MemoryLinkNetwork& network) {
  for (unsigned count = 0; count < 100; ++count) {
    auto packets = network.PendingPackets();
    if (packets.empty()) return;
    CHECK(network.Deliver(packets.front().id));
  }
  CHECK(false);
}
void Deliver(MemoryLinkNetwork& network, std::string const& source,
             std::string const& destination) {
  for (auto const& packet : network.PendingPackets()) {
    if (packet.source == source && packet.destination == destination) {
      CHECK(network.Deliver(packet.id)); return;
    }
  }
  CHECK(false);
}
void Drop(MemoryLinkNetwork& network, std::string const& source,
          std::string const& destination) {
  bool dropped = false;
  for (auto const& packet : network.PendingPackets()) {
    if (packet.source == source && packet.destination == destination) {
      CHECK(network.Drop(packet.id)); dropped = true;
    }
  }
  CHECK(dropped);
}

void TestLostRepliesScopeAndRestart() {
  Temporary temporary;
  MemoryLinkNetwork network;
  MemoryLink native_s{network, "S"}, native_a{network, "A"},
      native_b{network, "B"}, native_c{network, "C"}, native_other{network, "OTHER"};
  OfflineDirect direct_a, direct_b, direct_c, direct_other;
  auto service = std::make_unique<EditorMailboxService>(native_s, temporary.path);
  CHECK(!service->failed());
  {
    MemoryLink second_transport{network, "SECOND-SERVICE"};
    EditorMailboxService second{second_transport, temporary.path};
    CHECK(second.failed());
  }
  auto accept = [](auto const& source, auto const& bytes, IByteLink::Receiver const& receive) {
    receive(source, bytes); return true;
  };
  EditorMailboxClient a{direct_a, native_a, "A", "S", accept};
  bool apply = false;
  EditorMailboxClient b{direct_b, native_b, "B", "S",
      [&](auto const& source, auto const& bytes, IByteLink::Receiver const& receive) {
        if (!apply) return false;
        receive(source, bytes); return true;
      }};
  EditorMailboxClient c{direct_c, native_c, "C", "S", accept};
  EditorMailboxClient other{direct_other, native_other, "OTHER", "S", accept,
                             {}, "other.application"};
  native_a.SetReceiver([&](auto const& source, auto const& bytes) { a.OnBytes(source, bytes); });
  native_b.SetReceiver([&](auto const& source, auto const& bytes) { b.OnBytes(source, bytes); });
  native_c.SetReceiver([&](auto const& source, auto const& bytes) { c.OnBytes(source, bytes); });
  native_other.SetReceiver([&](auto const& source, auto const& bytes) { other.OnBytes(source, bytes); });
  std::set<ae::ObjId> applied;
  unsigned callbacks = 0;
  b.SetReceiver([&](auto const& source, auto const& bytes) {
    CHECK(source == "A");
    SharedSyncMessage message;
    CHECK(DeserializeSharedSyncMessage(bytes, message));
    applied.insert(message.event_id);
    ++callbacks;
  });
  ae::ObjId const document{123456};
  a.SetScope(document, "A", {"A", "B"});
  b.SetScope(document, "A", {"A", "B"});
  a.Service(0); b.Service(0); Drain(network);

  SharedSyncMessage message;
  EnsureEditorRegistration();
  ae::RamDomainStorage event_storage;
  ae::Domain event_domain{event_storage};
  auto event = ReplaceEvent::ptr::Create(ae::CreateWith{event_domain});
  event->inserted = {'x'}; event->author_uid = "A"; event->lamport = 1;
  message.node_id = document;
  message.packet_id = message.event_id = event.id();
  message.timestamp_us = 100;
  message.stamp = {"A", 1, event.id(), 100};
  CHECK(CaptureSharedGraph(*event, message.graph));
  std::vector<std::uint8_t> bytes;
  CHECK(SerializeSharedSyncMessage(message, bytes));
  CHECK(a.Send("B", bytes));
  Deliver(network, "A", "S");
  Drop(network, "S", "A");  // Lost Stored reply, after actual native Save.
  CHECK(service->Stats().stored == 1 && service->Stats().pending == 1);
  CHECK(a.Stats().stored == 0);
  service.reset();
  service = std::make_unique<EditorMailboxService>(native_s, temporary.path);
  CHECK(!service->failed() && service->Stats().stored == 1);
  CHECK(a.Send("B", bytes));
  Drain(network);
  CHECK(a.Stats().stored == 1 && a.Stats().delivered == 0);
  CHECK(service->Stats().stored == 1);

  service->Service(0);
  Drain(network);  // Recipient declines apply: no Delivered receipt.
  CHECK(service->Stats().delivered == 0 && callbacks == 0);
  apply = true;
  service->Service(1000000);
  Deliver(network, "S", "B");
  Drop(network, "B", "S");  // Lost recipient receipt: relay will repeat.
  CHECK(applied.size() == 1 && callbacks == 1);
  CHECK(service->Stats().pending == 1);
  service->Service(2000000);
  Deliver(network, "S", "B");
  Deliver(network, "B", "S");
  Drop(network, "S", "A");  // Lost Delivered reply after durable receipt.
  CHECK(applied.size() == 1 && callbacks == 2);
  CHECK(service->Stats().stored == 1 && service->Stats().delivered == 1);
  CHECK(a.Stats().delivered == 0);
  service.reset();

  ae::RamDomainStorage checkpoint;
  CHECK(LoadUserStorageFile(checkpoint, temporary.path));
  CHECK(checkpoint.state.contains(ae::ObjId{0x7e000002}));
  for (auto const& entry : checkpoint.state) {
    CHECK(!checkpoint.IsConstantObject(entry.first));
  }

  service = std::make_unique<EditorMailboxService>(native_s, temporary.path);
  CHECK(service->Stats().stored == 1 && service->Stats().delivered == 1);
  service->Service(0);
  CHECK(network.PendingPackets().empty() && callbacks == 2);
  CHECK(a.Send("B", bytes));
  Drain(network);
  CHECK(a.Stats().stored == 1 && a.Stats().delivered == 1);

  // Equal addressed packet identity with different bytes cannot replace the
  // durable entry; neither nonmembers nor another AppId may widen this scope.
  message.timestamp_us = 200;
  message.stamp.timestamp_us = 200;
  CHECK(SerializeSharedSyncMessage(message, bytes));
  CHECK(a.Send("B", bytes)); Drain(network);
  CHECK(service->Stats().stored == 1);
  c.SetScope(document, "C", {"A", "B", "C"});
  c.Service(0); CHECK(c.Send("B", bytes)); Drain(network);
  other.SetScope(document, "OTHER", {"OTHER", "B"});
  other.Service(0); CHECK(other.Send("B", bytes)); Drain(network);
  CHECK(service->Stats().stored == 1 && service->Stats().delivered == 1);
  CHECK(c.Stats().stored == 0 && other.Stats().stored == 0);
  std::cout << "PASS mailbox durable lost Stored/Delivered replies, idempotence, AppId/member scope\n";
}
}  // namespace
int main() {
  EnableNoninteractiveCrt();
  TestLostRepliesScopeAndRestart();
}
