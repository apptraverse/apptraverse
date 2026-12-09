#include "editor_model.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "aether-objects/domain_storage/ram_domain_storage.h"
#include "apptraverse/memory_link.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_sync.h"

using namespace apptraverse;
using namespace apptraverse::example::shared_editor;

namespace {

#define CHECK(condition)                                                      \
  do {                                                                        \
    if (!(condition)) {                                                       \
      std::cerr << "CHECK failed: " #condition << " at " << __FILE__ << ':'    \
                << __LINE__ << '\n';                                          \
      std::exit(1);                                                           \
    }                                                                         \
  } while (false)

constexpr std::uint64_t kRetry = 100;

// Private RAM checkpoints exercise native Save/Load, without creating files or
// sharing SDK identities with an interactive demonstration.
struct Durable {
  ae::RamDomainStorage storage;
  ae::ObjId document_id;
  unsigned saves{};
};

struct Replica {
  Durable& durable;
  std::string author_uid;
  ae::RamDomainStorage storage;
  std::unique_ptr<ae::Domain> domain;
  Document::ptr document;
  std::unique_ptr<MemoryLink> link;
  std::unique_ptr<SharedSyncRuntime> sync;

  Replica(MemoryLinkNetwork& network, std::string endpoint, Durable& saved)
      : durable{saved}, author_uid{endpoint}, storage{saved.storage},
        domain{std::make_unique<ae::Domain>(storage)} {
    if (durable.document_id.is_valid()) {
      ae::DomainGraph graph{domain.get()};
      auto held = graph.LoadRoot(durable.document_id);
      CHECK(held && held.as<Document>());
      document = Document::ptr{domain.get(), durable.document_id, {}, held};
    }
    link = std::make_unique<MemoryLink>(network, endpoint);
    sync = std::make_unique<SharedSyncRuntime>(
        *domain, storage, *link, std::move(endpoint),
        [this] { return Persist(); }, kRetry);
    if (document.is_valid()) sync->RegisterNode(document);
  }

  ~Replica() {
    auto const saves = durable.saves;
    sync.reset();
    link.reset();
    document.Reset();
    domain.reset();
    CHECK(durable.saves == saves);  // Restart cannot hide a shutdown Save.
  }

  bool Persist() {
    CHECK(document.is_valid());
    ae::RamDomainStorage checkpoint;
    SavePersistedObjectGraphToRam(*document, checkpoint);
    storage = std::move(checkpoint);
    durable.storage = storage;
    durable.document_id = document.id();
    ++durable.saves;
    return true;
  }

  ae::ObjId Replace(std::size_t start, std::size_t count,
                    std::string const& text, std::uint64_t timestamp) {
    auto event = ReplaceEvent::ptr::Create(ae::CreateWith{*domain});
    bool const prepared = document->PrepareReplace(
        *event, start, count, text, author_uid);
    CHECK(prepared && document->CanApply(*event));
    auto const id = event.id();
    bool const committed = sync->CommitLocal(document.id(), event, timestamp);
    CHECK(committed && !sync->failed());
    return id;
  }

  void SetEditEnabled(ae::ObjId edit, bool enabled, std::uint64_t timestamp) {
    auto event = SetEditEnabledEvent::ptr::Create(ae::CreateWith{*domain});
    CHECK(document->PrepareSetEditEnabled(*event, edit, author_uid, enabled));
    CHECK(document->CanApply(*event));
    CHECK(sync->CommitLocal(document.id(), event, timestamp));
    CHECK(!sync->failed());
  }

  SharedPeerState& Peer(std::string const& endpoint) const {
    for (auto const& peer : document->local_state->peers) {
      if (peer->link->endpoint_uid == endpoint) return *peer;
    }
    CHECK(false);
    std::abort();
  }
};

struct Pair {
  MemoryLinkNetwork network;
  Durable disk_a, disk_b;
  std::unique_ptr<Replica> a, b;

  Pair() {
    RestartA();
    RestartB();
    std::vector<SharedLinkDescriptor::ptr> links;
    for (auto const* endpoint : {"A", "B"}) {
      auto descriptor = SharedLinkDescriptor::ptr::Create(
          ae::CreateWith{*a->domain});
      descriptor->endpoint_uid = endpoint;
      InitializeRuntimeNode(*descriptor);
      links.push_back(descriptor);
    }
    a->document = CreateDocument(*a->domain, std::move(links));
    a->sync->RegisterNode(a->document);
    CHECK(a->Persist());
    auto const id = a->document.id();
    b->sync->ExpectInitialState(id, "A", Document::kClassId,
        [this](SharedNode::ptr imported) {
          auto held = b->domain->Find(imported.id());
          CHECK(held && held.as<Document>());
          b->document = Document::ptr{b->domain.get(), imported.id(), {}, held};
        });
    CHECK(a->sync->QueueInitialState(id, "B"));
    Service(0);
    Drain();
    CHECK(a->Peer("B").initial_complete);
    Equal("");
  }

  void RestartA() {
    a.reset();
    a = std::make_unique<Replica>(network, "A", disk_a);
  }
  void RestartB() {
    b.reset();
    b = std::make_unique<Replica>(network, "B", disk_b);
  }

  void Service(std::uint64_t now) {
    network.AdvanceTo(now);
    a->sync->Service(now);
    b->sync->Service(now);
    CHECK(!a->sync->failed() && !b->sync->failed());
  }

  void Drain(bool reverse = false) {
    for (unsigned turn = 0; turn < 1000; ++turn) {
      auto packets = network.PendingPackets();
      if (packets.empty()) return;
      CHECK(network.Deliver(reverse ? packets.back().id : packets.front().id));
    }
    CHECK(false);
  }

  SharedSyncMessage Decode(MemoryLinkNetwork::Packet const& packet) const {
    SharedSyncMessage message;
    CHECK(DeserializeSharedSyncMessage(packet.bytes, message));
    return message;
  }

  MemoryLinkNetwork::Packet Packet(SharedSyncKind kind,
                                   std::string const& source,
                                   ae::ObjId event = {}) const {
    for (auto const& packet : network.PendingPackets()) {
      auto const message = Decode(packet);
      if (message.kind == kind && packet.source == source &&
          (!event.is_valid() || message.event_id == event)) return packet;
    }
    CHECK(false);
    return {};
  }

  void Equal(std::string const& expected) const {
    CHECK(a->document->TextUtf8() == expected);
    CHECK(b->document->TextUtf8() == expected);
    CHECK(a->document->VisibleIds() == b->document->VisibleIds());
    CHECK(a->document->atoms == b->document->atoms);
    CHECK(a->document->edits == b->document->edits);
    CHECK(a->document->toggles == b->document->toggles);
    CHECK(a->document->tombstones == b->document->tombstones);
    CHECK(a->document->max_lamport == b->document->max_lamport);
    CHECK(a->document->journal.size() == b->document->journal.size());
    CHECK(!a->sync->failed() && !b->sync->failed());
    CHECK(a->sync->rejected_messages() == 0);
    CHECK(b->sync->rejected_messages() == 0);
  }

  void Seed(std::string const& text) {
    a->Replace(0, 0, text, 10);
    Service(network.NowUs());
    Drain();
    Equal(text);
  }
};

void TestUnicodeReplaceAndValidation() {
  Pair pair;
  pair.Seed("A\xF0\x9F\x98\x80\xD0\x96" "e\xCC\x81");
  CHECK(pair.a->document->VisibleIds().size() == 5);
  pair.a->Replace(1, 2, "\xE4\xB8\xAD", 20);
  pair.Service(0);
  pair.Drain();
  pair.Equal("A\xE4\xB8\xAD" "e\xCC\x81");
  pair.b->Replace(0, 0, "\xCE\xBB", 30);
  pair.b->Replace(4, 1, "", 40);
  pair.Service(0);
  pair.Drain(true);
  pair.Equal("\xCE\xBB" "A\xE4\xB8\xAD" "e");

  auto const before = pair.a->document->TextUtf8();
  auto const journal = pair.a->document->journal.size();
  for (auto const& invalid : std::vector<std::string>{
           "\xC0\xAF", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xF0\x9F"}) {
    auto event = ReplaceEvent::ptr::Create(ae::CreateWith{*pair.a->domain});
    CHECK(!pair.a->document->PrepareReplace(*event, 0, 0, invalid));
  }
  auto event = ReplaceEvent::ptr::Create(ae::CreateWith{*pair.a->domain});
  CHECK(!pair.a->document->PrepareReplace(*event, 5, 0, "x"));
  CHECK(!pair.a->document->PrepareReplace(*event, 3, 2, "x"));
  CHECK(pair.a->document->TextUtf8() == before);
  CHECK(pair.a->document->journal.size() == journal);
  std::cout << "PASS Unicode scalar replacement and invalid input/ranges\n";
}

void TestConcurrentInsertionRuns() {
  Pair pair;
  pair.Seed("ab");
  pair.a->Replace(1, 0, "XX", 300);
  pair.b->Replace(1, 0, "YY", 200);
  CHECK(pair.a->document->TextUtf8() == "aXXb");
  CHECK(pair.b->document->TextUtf8() == "aYYb");
  pair.Service(0);
  pair.Drain(true);
  auto const text = pair.a->document->TextUtf8();
  CHECK(text == "aXXYYb" || text == "aYYXXb");
  pair.Equal(text);
  pair.RestartA();
  pair.RestartB();
  pair.Equal(text);
  std::cout << "PASS concurrent same-anchor runs and native cold restore\n";
}

void TestDeletedAnchorAndOverlappingReplacement() {
  {
    Pair pair;
    pair.Seed("abc");
    pair.a->Replace(1, 1, "", 300);
    pair.b->Replace(2, 0, "X", 200);
    pair.Service(0);
    pair.Drain(true);
    pair.Equal("aXc");
    // Tombstones remain valid insertion anchors after native Save/Load.
    pair.RestartA();
    pair.RestartB();
    pair.Equal("aXc");
  }
  {
    Pair pair;
    pair.Seed("abcde");
    pair.a->Replace(1, 3, "XY", 300);
    pair.b->Replace(2, 2, "Z", 200);
    pair.Service(0);
    pair.Drain();
    pair.Equal("aXYZe");
  }
  std::cout << "PASS deleted insertion anchor and overlapping replacement\n";
}

void TestChildBeforeAnchorAndDuplicateReplay() {
  Pair pair;
  auto const anchor = pair.a->Replace(0, 0, "q", 100);
  auto const child = pair.a->Replace(1, 0, "r", 200);
  pair.Service(0);
  auto const later = pair.Packet(SharedSyncKind::Event, "A", child);
  auto const duplicate = pair.network.Duplicate(later.id);
  CHECK(duplicate != 0);
  CHECK(pair.network.Deliver(later.id));
  CHECK(pair.b->document->TextUtf8().empty());
  CHECK(pair.network.Deliver(duplicate));
  CHECK(pair.b->document->TextUtf8().empty());
  CHECK(pair.b->document->journal.size() == 1);
  CHECK(pair.network.Deliver(
      pair.Packet(SharedSyncKind::Event, "A", anchor).id));
  pair.Drain(true);
  pair.Equal("qr");
  CHECK(pair.b->document->journal.size() == 2);
  std::cout << "PASS child-before-anchor, historical replay and duplicate packet\n";
}

void TestOfflineRestartAndLostAck() {
  Pair pair;
  pair.Seed("ab");
  pair.network.SetAvailability("B", LinkAvailability::Offline);
  auto const edit = pair.a->Replace(1, 0, "\xF0\x9F\x98\x80", 200);
  CHECK(pair.a->Peer("B").pending_packets.size() == 1);
  auto const frozen = pair.a->Peer("B").pending_packets.front();
  pair.Service(1);
  CHECK(pair.network.PendingPackets().empty());
  CHECK(pair.b->document->TextUtf8() == "ab");
  pair.RestartA();
  CHECK(pair.a->Peer("B").pending_packets.front() == frozen);
  pair.network.SetAvailability("B", LinkAvailability::Online);
  pair.Service(2);
  auto const first = pair.Packet(SharedSyncKind::Event, "A", edit);
  CHECK(first.bytes == frozen.bytes);
  CHECK(pair.network.Deliver(first.id));
  auto const ack = pair.Packet(SharedSyncKind::Ack, "B");
  CHECK(pair.network.Drop(ack.id));
  pair.RestartB();
  pair.Equal("a\xF0\x9F\x98\x80" "b");
  auto const events = pair.b->document->journal.size();
  pair.Service(2 + kRetry);
  auto const retry = pair.Packet(SharedSyncKind::Event, "A", edit);
  CHECK(retry.bytes == first.bytes);
  CHECK(pair.Decode(retry).packet_id == pair.Decode(first).packet_id);
  pair.Drain(true);
  pair.Equal("a\xF0\x9F\x98\x80" "b");
  CHECK(pair.b->document->journal.size() == events);
  CHECK(pair.a->Peer("B").pending_packets.empty());
  CHECK(pair.a->Peer("B").HasDelivered(edit));
  std::cout << "PASS offline queue, sender/receiver restart and lost ACK retry\n";
}

void TestAuthorUndoRedoPreservesConcurrentInsertion() {
  Pair pair;
  auto const original = pair.a->Replace(0, 0, "xy", 100);
  pair.Service(0);
  pair.Drain();
  pair.Equal("xy");
  auto const remote = pair.b->Replace(1, 0, "B", 200);
  // A has not seen B's insertion when undo is prepared. Stable edit identity
  // must suppress A's atoms without suppressing another author's descendants.
  pair.a->SetEditEnabled(original, false, 300);
  pair.Service(0);
  pair.Drain(true);
  pair.Equal("B");
  CHECK(!pair.a->document->EditEnabled(original));
  CHECK(pair.a->document->EditEnabled(remote));
  CHECK(pair.a->document->OwnEdits("A") == std::vector<ae::ObjId>{original});
  CHECK(pair.b->document->OwnEdits("B") == std::vector<ae::ObjId>{remote});

  auto unauthorized = SetEditEnabledEvent::ptr::Create(
      ae::CreateWith{*pair.b->domain});
  CHECK(!pair.b->document->PrepareSetEditEnabled(
      *unauthorized, original, "B", true));
  pair.RestartA();
  pair.RestartB();
  pair.Equal("B");
  pair.a->SetEditEnabled(original, true, 400);
  pair.Service(0);
  pair.Drain();
  pair.Equal("xBy");
  std::cout << "PASS author undo/redo preserves concurrent descendant insertion\n";
}

void TestUndoOverlappingDeletes() {
  Pair pair;
  pair.Seed("abcde");
  auto const deleted_a = pair.a->Replace(1, 2, "", 300);
  auto const deleted_b = pair.b->Replace(2, 2, "", 200);
  pair.Service(0);
  pair.Drain(true);
  pair.Equal("ae");
  pair.a->SetEditEnabled(deleted_a, false, 400);
  pair.Service(0);
  pair.Drain();
  pair.Equal("abe");  // B still deletes c and d.
  pair.b->SetEditEnabled(deleted_b, false, 500);
  pair.Service(0);
  pair.Drain(true);
  pair.Equal("abcde");
  pair.a->SetEditEnabled(deleted_a, true, 600);
  pair.Service(0);
  pair.Drain();
  pair.Equal("ade");
  pair.b->SetEditEnabled(deleted_b, true, 700);
  pair.Service(0);
  pair.Drain(true);
  pair.Equal("ae");
  pair.RestartA();
  pair.RestartB();
  pair.Equal("ae");
  std::cout << "PASS overlapping author deletes retain independent undo/redo\n";
}

void TestCaretAnchorsAcrossDeletedUnicode() {
  Pair pair;
  pair.Seed("A\xF0\x9F\x98\x80" "B");
  auto const caret = pair.a->document->MakeCaret(2);
  CHECK(caret && pair.a->document->ResolveCaret(*caret) == 2);
  CHECK(!pair.a->document->MakeCaret(4));
  pair.a->Replace(1, 1, "", 300);
  pair.b->Replace(2, 0, "X", 200);
  pair.Service(0);
  pair.Drain(true);
  pair.Equal("AXB");
  CHECK(pair.a->document->ResolveCaret(*caret) == 1);
  CHECK(pair.b->document->ResolveCaret(*caret) == 1);
  pair.RestartA(); pair.RestartB();
  CHECK(pair.a->document->ResolveCaret(*caret) == 1);
  CHECK(pair.b->document->ResolveCaret(*caret) == 1);
  std::cout << "PASS stable Unicode caret anchor across deletion and native restore\n";
}

}  // namespace

int main() {
  EnableNoninteractiveCrt();
  EnsureEditorRegistration();
  TestUnicodeReplaceAndValidation();
  TestConcurrentInsertionRuns();
  TestDeletedAnchorAndOverlappingReplacement();
  TestChildBeforeAnchorAndDuplicateReplay();
  TestOfflineRestartAndLostAck();
  TestAuthorUndoRedoPreservesConcurrentInsertion();
  TestUndoOverlappingDeletes();
  TestCaretAnchorsAcrossDeletedUnicode();
  std::cout << "PASS shared editor native replica regression suite\n";
}
