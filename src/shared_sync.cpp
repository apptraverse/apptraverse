#include "apptraverse/shared_sync.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <set>
#include <utility>

#include "aether-miscpp/serialization/binary_archive.h"
#include "aether-miscpp/format/format.h"
#include "aether-objects/obj/registry.h"
#include "apptraverse/runtime_node.h"

namespace apptraverse {
namespace {

constexpr std::size_t kMaxDeferredAcks = 256;
constexpr std::uint16_t kRecoveryMinor = 4;
constexpr std::uint64_t kFastAckRetryIntervals = 4;

struct SharedSyncRecoveryFrame {
  std::uint16_t major;
  std::uint16_t minor;
  SharedSyncKind kind;
  ae::ObjId node_id;
  ae::ObjId session_id;
  ae::ObjId packet_id;
  std::vector<SharedStreamCursor> saved_prefixes;
  AE_REFLECT_MEMBERS(major, minor, kind, node_id, session_id, packet_id, saved_prefixes)
};

bool IsRecoveryKind(SharedSyncKind kind) {
  return kind >= SharedSyncKind::Resume && kind <= SharedSyncKind::Saved;
}

bool ValidRecoveryFrame(SharedSyncRecoveryFrame const& frame) {
  if (frame.major != 1 || frame.minor != kRecoveryMinor ||
      !IsRecoveryKind(frame.kind) || !frame.node_id.is_valid() ||
      !frame.session_id.is_valid()) {
    return false;
  }
  if (frame.packet_id.is_valid() != (frame.kind != SharedSyncKind::Resume &&
                                    frame.kind != SharedSyncKind::Saved)) {
    return false;
  }
  if (frame.kind != SharedSyncKind::ResumeConfirm && frame.kind != SharedSyncKind::Saved) {
    return frame.saved_prefixes.empty();
  }
  std::string_view previous;
  for (auto const& cursor : frame.saved_prefixes) {
    if (cursor.author_uid <= previous || cursor.index == 0 || cursor.timestamp_us == 0) {
      return false;
    }
    previous = cursor.author_uid;
  }
  return true;
}

std::uint64_t RetryDeadline(std::uint64_t now, std::uint64_t interval) {
  auto const max = std::numeric_limits<std::uint64_t>::max();
  return interval > max - now ? max : now + interval;
}

std::string TransportIdentity(ae::ObjId node, ae::ObjId packet) {
  return ae::Format("{}:{}", node, packet);
}

// The original 1.0 schema remains a native reflected type so persisted frozen
// packets can still be decoded without changing their identity or bytes.
struct SharedSyncMessageV0 {
  std::uint16_t major;
  std::uint16_t minor;
  SharedSyncKind kind;
  SharedSyncKind acknowledged_kind;
  ae::ObjId node_id;
  ae::ObjId packet_id;
  ae::ObjId event_id;
  std::uint64_t timestamp_us;
  SharedGraphSnapshot graph;
  std::vector<ae::ObjId> covered_events;
  AE_REFLECT_MEMBERS(major, minor, kind, acknowledged_kind, node_id, packet_id,
                    event_id, timestamp_us, graph, covered_events)
};

struct SharedSyncMessageV1 {
  std::uint16_t major;
  std::uint16_t minor;
  SharedSyncKind kind;
  SharedSyncKind acknowledged_kind;
  ae::ObjId node_id;
  ae::ObjId packet_id;
  ae::ObjId event_id;
  std::uint64_t timestamp_us;
  SharedGraphSnapshot graph;
  std::vector<ae::ObjId> covered_events;
  SharedAdmissionPlan admission;
  AE_REFLECT_MEMBERS(major, minor, kind, acknowledged_kind, node_id, packet_id,
                    event_id, timestamp_us, graph, covered_events, admission)
};

struct SharedSyncMessageV2 {
  std::uint16_t major;
  std::uint16_t minor;
  SharedSyncKind kind;
  SharedSyncKind acknowledged_kind;
  ae::ObjId node_id;
  ae::ObjId packet_id;
  ae::ObjId event_id;
  std::uint64_t timestamp_us;
  SharedGraphSnapshot graph;
  std::vector<ae::ObjId> covered_events;
  SharedAdmissionPlan admission;
  SharedEventStamp stamp;
  std::vector<SharedEventStamp> stream_events;
  SharedStreamCursor received_prefix;
  AE_REFLECT_MEMBERS(major, minor, kind, acknowledged_kind, node_id, packet_id,
                    event_id, timestamp_us, graph, covered_events, admission,
                    stamp, stream_events, received_prefix)
};

bool HasAdmission(SharedAdmissionPlan const& plan) {
  return plan.join_event_id.is_valid();
}

bool ValidAdmission(SharedAdmissionPlan const& plan) {
  if (!plan.is_valid()) {
    return false;
  }
  std::set<ae::ObjId> distinct;
  for (auto const id : plan.covered_events) {
    if (!id.is_valid() || !distinct.insert(id).second) {
      return false;
    }
  }
  return distinct.count(plan.join_event_id) != 0;
}

SharedSyncMessageV0 LegacyMessage(SharedSyncMessage const& message) {
  return {message.major, message.minor, message.kind, message.acknowledged_kind,
          message.node_id, message.packet_id, message.event_id,
          message.timestamp_us, message.graph, message.covered_events};
}

SharedSyncMessage CurrentMessage(SharedSyncMessageV0 old) {
  SharedSyncMessage message;
  message.major = old.major;
  message.minor = old.minor;
  message.kind = old.kind;
  message.acknowledged_kind = old.acknowledged_kind;
  message.node_id = old.node_id;
  message.packet_id = old.packet_id;
  message.event_id = old.event_id;
  message.timestamp_us = old.timestamp_us;
  message.graph = std::move(old.graph);
  message.covered_events = std::move(old.covered_events);
  return message;
}

SharedSyncMessageV1 LegacyAdmissionMessage(SharedSyncMessage const& message) {
  return {message.major, message.minor, message.kind, message.acknowledged_kind,
          message.node_id, message.packet_id, message.event_id,
          message.timestamp_us, message.graph, message.covered_events,
          message.admission};
}

SharedSyncMessage CurrentMessage(SharedSyncMessageV1 old) {
  auto message = CurrentMessage(SharedSyncMessageV0{
      old.major, old.minor, old.kind, old.acknowledged_kind, old.node_id,
      old.packet_id, old.event_id, old.timestamp_us, std::move(old.graph),
      std::move(old.covered_events)});
  message.admission = std::move(old.admission);
  return message;
}

SharedSyncMessageV2 LegacyIndexedMessage(SharedSyncMessage const& message) {
  return {message.major, message.minor, message.kind, message.acknowledged_kind,
          message.node_id, message.packet_id, message.event_id,
          message.timestamp_us, message.graph, message.covered_events,
          message.admission, message.stamp, message.stream_events,
          message.received_prefix};
}

SharedSyncMessage CurrentMessage(SharedSyncMessageV2 old) {
  auto message = CurrentMessage(SharedSyncMessageV1{
      old.major, old.minor, old.kind, old.acknowledged_kind, old.node_id,
      old.packet_id, old.event_id, old.timestamp_us, std::move(old.graph),
      std::move(old.covered_events), std::move(old.admission)});
  message.stamp = std::move(old.stamp);
  message.stream_events = std::move(old.stream_events);
  message.received_prefix = std::move(old.received_prefix);
  return message;
}

bool Includes(std::vector<ae::ObjId> const& ids, ae::ObjId id) {
  return std::find(ids.begin(), ids.end(), id) != ids.end();
}

bool IsTargetClass(Event const& event, SharedNode const& node) {
  return ae::Registry::GetRegistry().GenerationDistance(
             event.TargetClassId(), node.GetClassId()) >= 0;
}

EventRecord const* FindRecord(SharedNode const& node, ae::ObjId id) {
  auto const found = std::find_if(node.journal.begin(), node.journal.end(),
      [id](auto const& record) { return record.event.id() == id; });
  return found == node.journal.end() ? nullptr : &*found;
}

bool HasFrozenRelay(SharedNode const& node, SharedSyncMessage const& message,
                    std::vector<std::uint8_t> const& bytes) {
  return std::any_of(node.local_state->peers.begin(), node.local_state->peers.end(),
                     [&](auto const& peer) {
    auto const* pending = peer->FindPending(message.packet_id);
    return pending != nullptr && pending->stamp == message.stamp &&
           pending->bytes == bytes;
  });
}

std::vector<ae::ObjId> JournalIds(SharedNode const& node) {
  std::vector<ae::ObjId> ids;
  for (auto const& record : node.journal) {
    ids.push_back(record.event.id());
  }
  return ids;
}

std::vector<std::string> Members(SharedNode const& node) {
  std::vector<std::string> result;
  for (auto const& link : node.links) { result.push_back(link->endpoint_uid); }
  std::sort(result.begin(), result.end());
  return result;
}

std::vector<SharedStreamCursor> CaptureSavedPrefixes(SharedNode const& node) {
  auto const members = Members(node);
  std::vector<SharedEventStamp const*> ordered;
  ordered.reserve(node.local_state->stream_events.size());
  for (auto const& stamp : node.local_state->stream_events) {
    if (std::binary_search(members.begin(), members.end(), stamp.author_uid)) {
      ordered.push_back(&stamp);
    }
  }
  std::sort(ordered.begin(), ordered.end(), [](auto const* left, auto const* right) {
    return std::tie(left->author_uid, left->index) < std::tie(right->author_uid, right->index);
  });
  std::vector<SharedStreamCursor> prefixes;
  for (auto const* stamp : ordered) {
    if (stamp->index == 1) {
      prefixes.push_back({stamp->author_uid, stamp->index, stamp->timestamp_us});
    } else if (!prefixes.empty() && prefixes.back().author_uid == stamp->author_uid &&
               stamp->index - 1 == prefixes.back().index) {
      prefixes.back().index = stamp->index;
      prefixes.back().timestamp_us = stamp->timestamp_us;
    }
  }
  return prefixes;
}

SharedStreamCursor const* Receipt(SharedProgressMarker const& marker,
                                  std::string const& author) {
  auto const found = std::find_if(marker.received.begin(), marker.received.end(),
      [&](auto const& cursor) { return cursor.author_uid == author; });
  return found == marker.received.end() ? nullptr : &*found;
}

bool Dominates(SharedProgressMarker const& newer,
                 SharedProgressMarker const& older) {
  if (newer.members != older.members ||
      newer.through_timestamp_us < older.through_timestamp_us) { return false; }
  for (auto const& old : older.received) {
    auto const* current = Receipt(newer, old.author_uid);
    if (current == nullptr || current->index < old.index ||
        current->timestamp_us < old.timestamp_us ||
        (current->index == old.index && current->timestamp_us != old.timestamp_us)) {
      return false;
    }
  }
  return true;
}

std::vector<ae::ObjId> CoveredIds(SharedNode const& node,
    std::vector<SharedEventStamp> const& stamps, std::uint64_t checkpoint) {
  std::set<std::pair<std::uint64_t, ae::ObjId>> ordered;
  for (auto const& record : node.journal) {
    ordered.emplace(record.order.timestamp_us, record.event.id());
  }
  for (auto const& stamp : stamps) {
    if (stamp.timestamp_us <= checkpoint) {
      ordered.emplace(stamp.timestamp_us, stamp.event_id);
    }
  }
  std::vector<ae::ObjId> ids;
  for (auto const& [time, id] : ordered) { ids.push_back(id); }
  return ids;
}

// Index and time are durable author state, scoped to this SharedNode. Explicit
// time never silently changes; automatic time tolerates a clock rollback.
bool NextStamp(SharedNode const& node, std::string const& author,
               ae::ObjId event_id, std::uint64_t requested,
               SharedEventStamp& stamp) {
  std::uint64_t last_index = 0;
  auto last_time = node.local_state->timestamp_floor;
  last_time = std::max(last_time, node.local_state->checkpoint_us);
  if (auto const* progress = node.local_state->FindProgress(author)) {
    last_time = std::max(last_time, progress->through_timestamp_us);
  }
  for (auto const& known : node.local_state->stream_events) {
    if (known.author_uid == author) {
      last_index = std::max(last_index, known.index);
      last_time = std::max(last_time, known.timestamp_us);
    }
  }
  // Legacy local origins have no invented indexes, but their time still binds
  // the upgraded author's chronological generation contract.
  for (auto const id : node.local_state->local_events) {
    if (auto const* record = FindRecord(node, id)) {
      last_time = std::max(last_time, record->order.timestamp_us);
    }
  }
  auto const max = std::numeric_limits<std::uint64_t>::max();
  if (last_index == max || last_time == max) {
    return false;
  }
  auto time = requested;
  if (time == 0) {
    auto floor = last_time;
    if (!node.journal.empty()) {
      floor = std::max(floor, node.journal.back().order.timestamp_us);
    }
    if (floor == max) {
      return false;
    }
    time = std::max(SystemUtcMicros(), floor + 1);
  }
  if (time <= last_time) {
    return false;
  }
  stamp = {author, last_index + 1, event_id, time};
  return true;
}

bool ValidateSnapshotStreams(SharedNode const& node,
                             std::vector<SharedEventStamp> const& stamps,
                             std::uint64_t checkpoint) {
  if (std::any_of(node.journal.begin(), node.journal.end(), [&](auto const& r) {
        return r.order.timestamp_us <= checkpoint;
      })) { return false; }
  std::set<ae::ObjId> events;
  std::map<std::string, std::map<std::uint64_t, std::uint64_t>> streams;
  for (auto const& stamp : stamps) {
    auto const* record = FindRecord(node, stamp.event_id);
    if (!stamp.is_valid() ||
        (record == nullptr && stamp.timestamp_us > checkpoint) ||
        (record != nullptr && record->order.timestamp_us != stamp.timestamp_us) ||
        !events.insert(stamp.event_id).second ||
        !std::any_of(node.links.begin(), node.links.end(), [&](auto const& link) {
          return link->endpoint_uid == stamp.author_uid;
        }) ||
        !streams[stamp.author_uid].emplace(stamp.index, stamp.timestamp_us).second) {
      return false;
    }
  }
  for (auto const& [author, stream] : streams) {
    std::uint64_t previous = 0;
    for (auto const& [index, time] : stream) {
      if (time <= previous) {
        return false;
      }
      previous = time;
    }
  }
  return true;
}

// Trial insertion is isolated: failed out-of-order replay may partially mutate
// its target. Both the current node and the incoming Event use native layers.
bool CanInsert(SharedNode const& node, SharedGraphSnapshot const& event_graph,
                std::uint64_t timestamp_us, std::string const& joining_endpoint = {}) {
  SharedGraphSnapshot current;
  if (!CaptureSharedGraph(node, current)) {
    return false;
  }
  ae::RamDomainStorage scratch;
  scratch.state = std::move(current.layers);
  ae::Domain domain{scratch};
  ae::DomainGraph graph{&domain, ae::GraphSerializationScope::NetworkShared};
  auto held = graph.LoadRoot(node.obj_id);
  if (!held || ae::Registry::GetRegistry().GenerationDistance(
                   SharedNode::kClassId, held->GetClassId()) < 0) {
    return false;
  }
  auto* trial = held.as<SharedNode>();
  ae::Ptr<ae::Obj> imported;
  if (!ImportSharedGraphNewObjects(event_graph, domain, scratch, imported)) {
    return false;
  }
  if (ae::Registry::GetRegistry().GenerationDistance(
          Event::kClassId, imported->GetClassId()) < 0) {
    return false;
  }
  auto* event = imported.as<Event>();
  if (!IsTargetClass(*event, *trial)) {
    return false;
  }
  Event::ptr reference{&domain, event->obj_id, {}, imported};
  bool const inserted = trial->TryInsertJournalEvent(
      EventRecord{.event = std::move(reference),
                   .order = {.timestamp_us = timestamp_us},
                   .retained_since_us = SystemUtcMicros()});
  if (!inserted) {
    return false;
  }
  return joining_endpoint.empty() ||
         std::count_if(trial->links.begin(), trial->links.end(),
             [&](auto const& link) {
               return link->endpoint_uid == joining_endpoint;
             }) == 1;
}

void InsertValidated(SharedNode& node, Event::ptr event,
                      std::uint64_t timestamp_us) {
  bool const applied = node.TryInsertJournalEvent(
      EventRecord{.event = std::move(event),
                   .order = {.timestamp_us = timestamp_us},
                   .retained_since_us = SystemUtcMicros()});
  if (!applied) {
    std::fputs("Validated SharedNode insertion failed\n", stderr);
    std::abort();
  }
}

bool ValidMessageShape(SharedSyncMessage const& message) {
  if (message.major != 1 || message.minor > 3 ||
      !message.node_id.is_valid() || !message.packet_id.is_valid()) {
    return false;
  }
  if ((message.kind != SharedSyncKind::Progress &&
       message.progress != SharedProgressMarker{}) ||
      (message.kind != SharedSyncKind::InitialState && message.checkpoint_us != 0) ||
      (message.minor < 3 && (message.progress != SharedProgressMarker{} ||
                             message.checkpoint_us != 0))) { return false; }
  bool const empty_stamp = message.stamp == SharedEventStamp{};
  bool const empty_prefix = message.received_prefix == SharedStreamCursor{};
  if (message.minor < 2 && (!empty_stamp || !empty_prefix ||
                            !message.stream_events.empty())) {
    return false;
  }
  if (message.kind != SharedSyncKind::InitialState &&
      !message.stream_events.empty()) {
    return false;
  }
  bool const event_ack = message.kind == SharedSyncKind::Ack &&
                        message.acknowledged_kind == SharedSyncKind::Event;
  if (message.minor >= 2 &&
      (message.kind == SharedSyncKind::Event || event_ack)) {
    if (!message.stamp.is_valid() ||
        message.stamp.event_id != message.event_id ||
        message.packet_id != message.event_id) {
      return false;
    }
    if (event_ack) {
      auto const& prefix = message.received_prefix;
      if (prefix.author_uid != message.stamp.author_uid ||
          ((prefix.index == 0) != (prefix.timestamp_us == 0))) {
        return false;
      }
    } else if (!empty_prefix ||
               message.stamp.timestamp_us != message.timestamp_us) {
      return false;
    }
  } else if (!empty_stamp || !empty_prefix) {
    return false;
  }
  auto const& plan = message.admission;
  if (HasAdmission(plan)) {
    if (message.minor == 0 || !ValidAdmission(plan)) {
      return false;
    }
  } else if (plan.snapshot_id.is_valid() || !plan.host_endpoint.empty() ||
             !plan.joining_endpoint.empty() || !plan.covered_events.empty()) {
    return false;
  }
  switch (message.kind) {
    case SharedSyncKind::InitialState:
      return !message.event_id.is_valid() && message.timestamp_us == 0 &&
             message.graph.root_id == message.node_id &&
             (!HasAdmission(plan) ||
              (plan.snapshot_id == message.packet_id &&
               plan.covered_events == message.covered_events));
    case SharedSyncKind::Event:
      return message.event_id.is_valid() && message.timestamp_us != 0 &&
             message.graph.root_id == message.event_id &&
             message.covered_events.empty() &&
             (!HasAdmission(plan) || plan.join_event_id == message.event_id);
    case SharedSyncKind::Ack:
      return (message.acknowledged_kind == SharedSyncKind::InitialState ||
              message.acknowledged_kind == SharedSyncKind::Event ||
              (message.minor >= 1 &&
               message.acknowledged_kind == SharedSyncKind::CoverageReceipt) ||
              (message.minor >= 3 &&
               message.acknowledged_kind == SharedSyncKind::Progress)) &&
             message.graph.layers.empty() && !message.graph.root_id.is_valid() &&
             message.covered_events.empty() && message.timestamp_us == 0 &&
             !HasAdmission(plan);
    case SharedSyncKind::CoverageReceipt:
      return message.minor >= 1 && HasAdmission(plan) &&
             message.packet_id == plan.snapshot_id &&
             message.event_id == plan.join_event_id &&
             message.graph.layers.empty() && !message.graph.root_id.is_valid() &&
             message.covered_events.empty() && message.timestamp_us == 0;
    case SharedSyncKind::Progress:
      return message.minor >= 3 && message.progress.is_valid() &&
             message.packet_id == message.progress.marker_id &&
             message.event_id == message.packet_id && !HasAdmission(plan) &&
             message.graph.layers.empty() && !message.graph.root_id.is_valid() &&
             message.covered_events.empty() && message.timestamp_us == 0;
    default:
      return false;
  }
}

}  // namespace

bool SerializeSharedSyncMessage(SharedSyncMessage const& message,
                                std::vector<std::uint8_t>& bytes) {
  if (message.minor == kRecoveryMinor) {
    SharedSyncRecoveryFrame frame{message.major, message.minor, message.kind,
        message.node_id, message.session_id, message.packet_id, message.saved_prefixes};
    if (!ValidRecoveryFrame(frame)) return false;
    std::vector<std::uint8_t> output;
    ae::seri::BinaryVectorBuffer buffer{output};
    ae::seri::BinaryArchive archive{buffer};
    if (archive.Save(frame).IsErr()) return false;
    bytes = std::move(output);
    return true;
  }
  if (message.minor > 3 || IsRecoveryKind(message.kind) ||
      message.session_id.is_valid() || !message.saved_prefixes.empty()) {
    return false;
  }
  // The old reflected tuple cannot carry admission metadata or its control
  // messages. Reject a lossy downgrade rather than silently dropping that state.
  if (message.minor == 0 &&
      (message.admission != SharedAdmissionPlan{} ||
       message.kind == SharedSyncKind::CoverageReceipt ||
       (message.kind == SharedSyncKind::Ack &&
        message.acknowledged_kind == SharedSyncKind::CoverageReceipt))) {
    return false;
  }
  if (message.minor < 2 &&
      (message.stamp != SharedEventStamp{} || !message.stream_events.empty() ||
       message.received_prefix != SharedStreamCursor{})) {
    return false;
  }
  if (message.minor < 3 &&
      (message.progress != SharedProgressMarker{} || message.checkpoint_us != 0 ||
       message.kind == SharedSyncKind::Progress ||
       (message.kind == SharedSyncKind::Ack &&
        message.acknowledged_kind == SharedSyncKind::Progress))) { return false; }
  std::vector<std::uint8_t> output;
  ae::seri::BinaryVectorBuffer buffer{output};
  ae::seri::BinaryArchive archive{buffer};
  auto const saved = message.minor == 0 ? archive.Save(LegacyMessage(message))
      : message.minor == 1 ? archive.Save(LegacyAdmissionMessage(message))
      : message.minor == 2 ? archive.Save(LegacyIndexedMessage(message))
                           : archive.Save(message);
  if (saved.IsErr()) {
    return false;
  }
  bytes = std::move(output);
  return true;
}

bool DeserializeSharedSyncMessage(std::vector<std::uint8_t> const& bytes,
                                  SharedSyncMessage& message) {
  auto copy = bytes;
  ae::seri::BinaryVectorBuffer prefix_buffer{copy};
  ae::seri::BinaryArchive prefix{prefix_buffer};
  std::uint16_t major = 0;
  std::uint16_t minor = 0;
  if (prefix.Load(major).IsErr() || prefix.Load(minor).IsErr() ||
      major != 1 || minor > kRecoveryMinor) {
    return false;
  }
  ae::seri::BinaryVectorBuffer buffer{copy};
  ae::seri::BinaryArchive archive{buffer};
  SharedSyncMessage parsed;
  if (minor == kRecoveryMinor) {
    SharedSyncRecoveryFrame frame{};
    if (archive.Load(frame).IsErr() || archive.buffer().read_position() != copy.size() ||
        !ValidRecoveryFrame(frame)) {
      return false;
    }
    parsed.major = frame.major;
    parsed.minor = frame.minor;
    parsed.kind = frame.kind;
    parsed.node_id = frame.node_id;
    parsed.session_id = frame.session_id;
    parsed.packet_id = frame.packet_id;
    if (frame.kind == SharedSyncKind::FastAck) parsed.event_id = frame.packet_id;
    parsed.saved_prefixes = std::move(frame.saved_prefixes);
    message = std::move(parsed);
    return true;
  }
  bool loaded = false;
  if (minor == 0) {
    SharedSyncMessageV0 old;
    loaded = archive.Load(old).IsOk();
    if (loaded) {
      parsed = CurrentMessage(std::move(old));
    }
  } else if (minor == 1) {
    SharedSyncMessageV1 old;
    loaded = archive.Load(old).IsOk();
    if (loaded) {
      parsed = CurrentMessage(std::move(old));
    }
  } else if (minor == 2) {
    SharedSyncMessageV2 old;
    loaded = archive.Load(old).IsOk();
    if (loaded) { parsed = CurrentMessage(std::move(old)); }
  } else {
    loaded = archive.Load(parsed).IsOk();
  }
  if (!loaded ||
      archive.buffer().read_position() != copy.size() ||
      !ValidMessageShape(parsed)) {
    return false;
  }
  message = std::move(parsed);
  return true;
}

SharedSyncRuntime::SharedSyncRuntime(ae::Domain& domain,
    ae::IDomainStorage& storage, IByteLink& link, std::string local_endpoint,
    Persist persist, std::uint64_t retry_interval_us)
    : domain_{domain}, storage_{storage}, link_{link},
      local_endpoint_{std::move(local_endpoint)}, persist_{std::move(persist)},
      retry_interval_us_{retry_interval_us} {
  assert(!local_endpoint_.empty() && persist_ && retry_interval_us_ != 0);
  link_.SetReceiver([this](auto const& source, auto const& bytes) {
    OnBytes(source, bytes);
  });
}

SharedSyncRuntime::~SharedSyncRuntime() {
  link_.SetReceiver({});
  for (auto& [id, node] : nodes_) node->sync_ = nullptr;
}

bool SharedSyncRuntime::BindEventOrigin(std::uint32_t type, ae::ObjId id,
                                        ae::RamDomainStorage const& backing) {
  auto const authored = backing.object_scopes.find(id);
  auto const record = backing.state.find(id);
  if (authored == backing.object_scopes.end() || !authored->second.is_constant ||
      record == backing.state.end() || !record->second ||
      !record->second->contains(type) || !record->second->contains(Event::kClassId))
    return false;
  auto const scope = storage_.ReadObjectScope(id);
  if (!id.is_valid() || !scope || !scope->is_constant) return false;
  auto const layers = storage_.Enumerate(id);
  if (std::find(layers.begin(), layers.end(), type) == layers.end()) return false;
  return event_origins_.emplace(type, id).second;
}

bool SharedSyncRuntime::ValidateBoundGraph(SharedGraphSnapshot const& snapshot) const {
  return ValidateSharedGraphSnapshot(snapshot, 0, event_origins_);
}

void SharedSyncRuntime::SetRelayAuthority(RelayAuthority authority) {
  if (!authority) {
    SetRelayPolicy({});
    return;
  }
  SetRelayPolicy([authority = std::move(authority)](
      SharedNode const& node, SharedSyncMessage const& message,
      std::optional<std::string_view> endpoint) {
    auto const relay = authority(node, message);
    return !relay.empty() && (!endpoint || relay == *endpoint);
  });
}

void SharedSyncRuntime::SetRelayPolicy(RelayPolicy policy) {
  relay_policy_ = std::move(policy);
}

void SharedSyncRuntime::InitializeLocalState(SharedNode& node) {
  assert(!node.local_state.is_valid() && node.domain != nullptr);
  auto local = SharedNodeLocalState::ptr::Create(ae::CreateWith{*node.domain});
  local->peers.clear();
  local->local_events.clear();
  local->local_frames.clear();
  local->stream_events.clear();
  local->timestamp_floor = node.journal.empty()
      ? 0 : node.journal.back().order.timestamp_us;
  local->checkpoint_us = 0;
  local->progress_markers.clear();
  InitializeRuntimeNode(*local);
  local->SetImmediateEventCompaction(true);
  node.local_state = std::move(local);
}

void SharedSyncRuntime::RegisterNode(SharedNode::ptr node) {
  assert(node.is_valid() && node.is_loaded() && node.domain() == &domain_ &&
         node->local_state.is_valid());
  // These local Events record the current delivery ledger, not a shared
  // business replay history. Fold superseded ACK/progress/queue transitions
  // into their native bases, including when resuming an older checkpoint.
  for (auto const& peer : node->local_state->peers) {
    peer->SetImmediateEventCompaction(true);
  }
  node->local_state->SetImmediateEventCompaction(true);
  ReconcilePeers(*node);
  if (recoverable_delivery_ && !saved_prefixes_.contains(node.id())) {
    auto prefixes = CheckpointsDisabled() ? std::vector<SharedStreamCursor>{}
                                         : CaptureSavedPrefixes(*node);
    saved_prefixes_.emplace(node.id(), std::move(prefixes));
  }
  assert(!node->sync_ || node->sync_ == this);
  auto previous = nodes_.find(node.id());
  if (previous != nodes_.end()) previous->second->sync_ = nullptr;
  node->sync_ = this;
  nodes_[node.id()] = std::move(node);
}

void SharedSyncRuntime::UnregisterNode(ae::ObjId node_id) {
  auto found = nodes_.find(node_id);
  if (found != nodes_.end()) found->second->sync_ = nullptr;
  nodes_.erase(node_id);
  expected_.erase(node_id);
  std::erase_if(next_send_, [&](auto const& item) {
    return std::get<0>(item.first) == node_id;
  });
  std::erase_if(deferred_acks_, [&](auto const& item) {
    return std::get<0>(item.first) == node_id;
  });
  saved_prefixes_.erase(node_id);
  checkpoint_deadlines_.erase(node_id);
  std::erase_if(recovery_peers_, [&](auto const& item) { return item.first.first == node_id; });
}

void SharedSyncRuntime::ReconcilePeers(SharedNode& node) {
  auto const peers = node.local_state->peers;
  for (auto const& peer : peers) {
    auto const& endpoint = peer->link->endpoint_uid;
    if (std::none_of(node.links.begin(), node.links.end(), [&](auto const& link) {
          return link.id() == peer->link.id();
        })) {
      node.local_state->RemovePeer(endpoint);
      std::erase_if(next_send_, [&](auto const& item) {
        return std::get<0>(item.first) == node.obj_id &&
               std::get<1>(item.first) == endpoint;
      });
      std::erase_if(deferred_acks_, [&](auto const& item) {
        return std::get<0>(item.first) == node.obj_id &&
               std::get<1>(item.first) == endpoint;
      });
      recovery_peers_.erase(PeerKey{node.obj_id, endpoint});
    }
  }
  // Membership changes in the local metadata subtree are local Events.
  for (auto const& descriptor : node.links) {
    if (descriptor->endpoint_uid == local_endpoint_ ||
        FindPeer(node, descriptor->endpoint_uid).is_valid()) {
      continue;
    }
    auto peer = SharedPeerState::ptr::Create(ae::CreateWith{domain_});
    peer->link = descriptor;
    peer->delivered_events.clear();
    peer->pending_packets.clear();
    peer->initial_complete = false;
    peer->received_initial_packets.clear();
    peer->admission = {};
    peer->coverage_confirmed = false;
    peer->delivered_notices.clear();
    peer->acknowledged_streams.clear();
    InitializeRuntimeNode(*peer);
    peer->SetImmediateEventCompaction(true);
    node.local_state->AddPeer(std::move(peer));
  }
}

SharedNode::ptr SharedSyncRuntime::FindNode(ae::ObjId node_id) const {
  auto const found = nodes_.find(node_id);
  return found == nodes_.end() ? SharedNode::ptr{} : found->second;
}

SharedPeerState::ptr SharedSyncRuntime::FindPeer(SharedNode const& node,
                                                std::string const& endpoint) const {
  if (!node.local_state.is_valid()) {
    return {};
  }
  for (auto const& peer : node.local_state->peers) {
    if (peer->link->endpoint_uid == endpoint) {
      return peer;
    }
  }
  return {};
}

void SharedSyncRuntime::ExpectInitialState(ae::ObjId node_id,
    std::string source_endpoint, std::uint32_t expected_class_id,
    AttachInitial attach) {
  assert(node_id.is_valid() && !source_endpoint.empty() && attach &&
         expected_class_id != 0 && !FindNode(node_id).is_valid());
  expected_[node_id] = {std::move(source_endpoint), expected_class_id,
                         std::move(attach)};
}

bool SharedSyncRuntime::PersistState() {
  if (failed_ || !persist_()) {
    failed_ = true;
    return false;
  }
  return true;
}

void SharedSyncRuntime::EnableRecoverableDelivery() {
  assert(nodes_.empty());
  recoverable_delivery_ = true;
}

bool SharedSyncRuntime::EnableRecoverableDelivery(SharedSyncCheckpointPolicy policy) {
  if (!nodes_.empty() || (policy.interval && policy.interval->count() < 0)) return false;
  recoverable_delivery_ = true;
  checkpoint_policy_ = policy;
  return true;
}

bool SharedSyncRuntime::CheckpointsDisabled() const {
  return checkpoint_policy_ && !checkpoint_policy_->interval;
}

bool SharedSyncRuntime::RequestResume(ae::ObjId node_id,
                                      std::string const& destination) {
  auto node = FindNode(node_id);
  if (!recoverable_delivery_ || failed_ || !node.is_valid() ||
      !FindPeer(*node, destination).is_valid()) {
    return false;
  }
  auto& state = recovery_peers_[{node_id, destination}];
  state.receiving = {ae::ObjId::GenerateUnique(), {}};
  state.receiving_ready = false;
  state.next_resume = now_us_;
  return true;
}

bool SharedSyncRuntime::CommitCheckpoint(ae::ObjId node_id) {
  return CommitCheckpoints({&node_id, 1});
}

bool SharedSyncRuntime::CommitCheckpoints(std::span<ae::ObjId const> node_ids) {
  if (!recoverable_delivery_ || failed_ || CheckpointsDisabled()) return false;
  std::map<ae::ObjId, std::vector<SharedStreamCursor>> captured;
  for (auto const node_id : node_ids) {
    auto node = FindNode(node_id);
    if (!node.is_valid()) return false;
    if (checkpoint_policy_ && checkpoint_policy_->publish_progress) {
      if (!StageProgress(*node, 0)) {
        failed_ = true;
        return false;
      }
      StageCompaction(*node);
    }
    captured.emplace(node_id, CaptureSavedPrefixes(*node));
  }
  if (!PersistState()) return false;
  for (auto const& [node_id, prefixes] : captured) {
    saved_prefixes_.insert_or_assign(node_id, prefixes);
    checkpoint_deadlines_.erase(node_id);
  }
  std::vector<std::pair<PeerKey, ae::ObjId>> receivers;
  for (auto const& [key, state] : recovery_peers_) {
    if (state.receiving_ready && captured.contains(key.first)) {
      receivers.emplace_back(key, state.receiving.id);
    }
  }
  for (auto const& [key, session] : receivers) {
    SendRecovery(key.second, key.first, SharedSyncKind::Saved, {session, {}}, captured.at(key.first));
  }
  return true;
}

bool SharedSyncRuntime::ServiceCheckpoints(std::uint64_t now_us) {
  if (checkpoint_deadlines_.empty()) return true;
  assert(checkpoint_policy_ && checkpoint_policy_->interval);
  auto const interval = static_cast<std::uint64_t>(checkpoint_policy_->interval->count());
  std::vector<ae::ObjId> due;
  for (auto& [node_id, deadline] : checkpoint_deadlines_) {
    if (!deadline) deadline = RetryDeadline(now_us, interval);
    if (now_us >= *deadline) due.push_back(node_id);
  }
  return due.empty() || CommitCheckpoints(due);
}

void SharedSyncRuntime::ServiceResume(std::uint64_t now_us) {
  std::vector<PeerKey> outstanding;
  for (auto const& [key, state] : recovery_peers_) {
    if (state.receiving.id.is_valid() && !state.receiving_ready && now_us >= state.next_resume) {
      outstanding.push_back(key);
    }
  }
  for (auto const& key : outstanding) {
    auto found = recovery_peers_.find(key);
    if (found == recovery_peers_.end() || found->second.receiving_ready ||
        link_.Availability(key.second) == LinkAvailability::Offline) {
      continue;
    }
    auto& state = found->second;
    state.next_resume = RetryDeadline(now_us, retry_interval_us_);
    SendRecovery(key.second, key.first, SharedSyncKind::Resume, {state.receiving.id, {}});
  }
}

void SharedSyncRuntime::SendRecovery(std::string const& destination, ae::ObjId node_id,
                                     SharedSyncKind kind, SessionToken token,
                                     std::vector<SharedStreamCursor> const& prefixes) {
  if (failed_ || link_.Availability(destination) == LinkAvailability::Offline) return;
  SharedSyncMessage message;
  message.minor = kRecoveryMinor;
  message.kind = kind;
  message.node_id = node_id;
  message.session_id = token.id;
  message.packet_id = token.challenge;
  message.saved_prefixes = prefixes;
  std::vector<std::uint8_t> bytes;
  if (SerializeSharedSyncMessage(message, bytes)) link_.SendTransient(destination, bytes);
}

bool SharedSyncRuntime::QueueInitialState(ae::ObjId node_id,
                                          std::string const& destination, bool refresh_completed) {
  auto node = FindNode(node_id);
  if (failed_ || !node.is_valid()) {
    return false;
  }
  auto peer = FindPeer(*node, destination);
  if (!peer.is_valid() || (peer->initial_complete && !refresh_completed)) {
    return false;
  }
  for (auto const& pending : peer->pending_packets) {
    if (pending.initial) {
      return true;  // Already frozen; never rebuild from newer state.
    }
  }
  SharedSyncMessage message;
  message.kind = SharedSyncKind::InitialState;
  message.node_id = node_id;
  message.packet_id = ae::ObjId::GenerateUnique();
  message.checkpoint_us = node->local_state->checkpoint_us;
  message.covered_events = CoveredIds(*node, node->local_state->stream_events,
                                      message.checkpoint_us);
  message.stream_events = node->local_state->stream_events;
  if (!CaptureSharedGraph(*node, message.graph)) {
    return false;
  }
  SharedPendingPacket pending;
  pending.packet_id = message.packet_id;
  pending.initial = true;
  pending.covered_events = message.covered_events;
  if (!SerializeSharedSyncMessage(message, pending.bytes)) {
    return false;
  }
  peer->QueuePacket(std::move(pending));
  return PersistState();
}

bool SharedSyncRuntime::QueueLocalEvents(SharedNode& node) {
  for (auto const id : node.local_state->local_events) {
    auto const* record = FindRecord(node, id);
    assert(record != nullptr);  // Closed origins are retired with the prefix.
    for (auto const& peer : node.local_state->peers) {
      if (peer->HasDelivered(id) || peer->IsCoveredByAdmission(id)) {
        continue;
      }
      bool const queued = std::any_of(peer->pending_packets.begin(),
          peer->pending_packets.end(), [&](auto const& packet) {
            return (!packet.coverage_notice && packet.event_id == id) ||
                   (packet.initial && Includes(packet.covered_events, id));
          });
      if (queued) {
        continue;
      }
      auto const* frame = node.local_state->FindLocalFrame(id);
      if (frame == nullptr) {
        // Old local metadata may have retained only IDs. It cannot recreate a
        // lost pre-Apply closure from newer dependency state. Never invent it.
        // Queueing runs after insertion and may already have staged packets.
        // Stop Service from sending them without a successful checkpoint.
        failed_ = true;
        return false;
      }
      peer->QueuePacket(*frame);
    }
  }
  return true;
}

bool SharedSyncRuntime::RelayAllowed(
    SharedNode const& node, SharedSyncMessage const& message,
    std::optional<std::string_view> endpoint) const {
  return relay_policy_ && message.kind == SharedSyncKind::Event &&
         message.minor >= 2 && !HasAdmission(message.admission) &&
         relay_policy_(node, message, endpoint);
}

bool SharedSyncRuntime::QueueRelayedEvent(
    SharedNode& node, std::string const& source, SharedSyncMessage const& message,
    std::vector<std::uint8_t> const& bytes) {
  bool queued = false;
  for (auto const& peer : node.local_state->peers) {
    auto const& destination = peer->link->endpoint_uid;
    if (destination == source || destination == message.stamp.author_uid ||
        peer->HasDelivered(message.event_id) ||
        peer->IsCoveredByAdmission(message.event_id) ||
        peer->FindPending(message.packet_id) != nullptr) {
      continue;
    }
    SharedPendingPacket packet;
    packet.packet_id = message.packet_id;
    packet.event_id = message.event_id;
    packet.bytes = bytes;
    packet.stamp = message.stamp;
    peer->QueuePacket(std::move(packet));
    queued = true;
  }
  return queued;
}

bool SharedSyncRuntime::RecoverRetainedRelays(
    ae::ObjId node_id, ImmutableRelayEvent const& immutable) {
  auto node = FindNode(node_id);
  if (failed_ || !node.is_valid() || !relay_policy_ || !immutable) return false;
  bool queued = false;
  for (auto const& record : node->journal) {
    auto const id = record.event.id();
    auto const* stamp = node->local_state->FindStreamEvent(id);
    if (!stamp || stamp->author_uid == local_endpoint_ ||
        !FindPeer(*node, stamp->author_uid).is_valid() ||
        !immutable(*record.event, stamp->author_uid)) {
      continue;
    }
    SharedSyncMessage message;
    message.node_id = node_id;
    message.packet_id = id;
    message.event_id = id;
    message.timestamp_us = record.order.timestamp_us;
    message.stamp = *stamp;
    std::vector<std::uint8_t> bytes;
    if (stamp->timestamp_us != message.timestamp_us ||
        !CaptureSharedGraph(*record.event, message.graph) ||
        !RelayAllowed(*node, message, local_endpoint_) ||
        !SerializeSharedSyncMessage(message, bytes)) {
      failed_ = true;
      return false;
    }
    if (QueueRelayedEvent(*node, stamp->author_uid, message, bytes)) queued = true;
  }
  return !queued || PersistState();
}

bool SharedSyncRuntime::InstallAdmission(SharedNode& node,
                                          SharedAdmissionPlan const& plan) {
  auto peer = FindPeer(node, plan.joining_endpoint);
  if (!peer.is_valid() || (peer->admission.is_valid() && peer->admission != plan)) {
    return false;
  }
  peer->InstallAdmission(plan);
  return true;
}

bool SharedSyncRuntime::QueueCoverageReceipts(SharedNode& node,
                                               SharedAdmissionPlan const& plan) {
  assert(plan.host_endpoint == local_endpoint_);
  for (auto const& peer : node.local_state->peers) {
    // A later admission's initial snapshot already contains this Join. That
    // recipient never installed this older admission plan and has no local
    // delivery obligation for its covered history, so it needs no receipt.
    if (peer->link->endpoint_uid == plan.joining_endpoint ||
        peer->IsCoveredByAdmission(plan.join_event_id) ||
        peer->HasNoticeDelivered(plan.snapshot_id) ||
        peer->FindPending(plan.snapshot_id) != nullptr) {
      continue;
    }
    SharedSyncMessage notice;
    notice.kind = SharedSyncKind::CoverageReceipt;
    notice.node_id = node.obj_id;
    notice.packet_id = plan.snapshot_id;
    notice.event_id = plan.join_event_id;
    notice.admission = plan;
    SharedPendingPacket pending;
    pending.packet_id = plan.snapshot_id;
    pending.event_id = plan.join_event_id;
    pending.coverage_notice = true;
    pending.admission = plan;
    if (!SerializeSharedSyncMessage(notice, pending.bytes)) {
      return false;
    }
    peer->QueuePacket(std::move(pending));
  }
  return true;
}

void SharedSyncRuntime::SetMembershipAuthority(std::string endpoint) {
  membership_authority_ = std::move(endpoint);
}

void SharedSyncRuntime::SetInitialRetryInterval(ae::ObjId node_id, std::string const& peer,
                                                std::uint64_t interval_us) {
  auto node = FindNode(node_id);
  if (!node.is_valid() || !FindPeer(*node, peer).is_valid()) return;
  recovery_peers_[{node_id, peer}].initial_retry_interval_us = interval_us;
}

bool SharedSyncRuntime::RemovePeer(ae::ObjId node_id, RemoveSharedLinkEvent::ptr event) {
  auto node = FindNode(node_id);
  if (membership_authority_ != local_endpoint_ || !node.is_loaded() ||
      !event.is_loaded() || event->endpoint_uid == local_endpoint_ ||
      !FindPeer(*node, event->endpoint_uid).is_loaded()) return false;
  return CommitLocal(node_id, std::move(event));
}

bool SharedSyncRuntime::CommitLocal(ae::ObjId node_id, Event::ptr event,
                                    std::uint64_t timestamp_us) {
  auto node = FindNode(node_id);
  if (failed_ || !node.is_valid() || !event.is_valid() ||
      !event.is_loaded() || event.domain() != &domain_ ||
      !IsTargetClass(*event, *node) || FindRecord(*node, event.id()) != nullptr) {
    return false;
  }
  if (event->GetClassId() == RemoveSharedLinkEvent::kClassId &&
      (membership_authority_ != local_endpoint_ ||
       static_cast<RemoveSharedLinkEvent&>(*event).endpoint_uid == local_endpoint_)) {
    return false;
  }
  SharedEventStamp stamp;
  if (!NextStamp(*node, local_endpoint_, event.id(), timestamp_us, stamp)) {
    return false;
  }
  timestamp_us = stamp.timestamp_us;
  SharedGraphSnapshot frozen;
  if (!CaptureSharedGraph(*event, frozen) ||
      (!event_origins_.empty() && !ValidateBoundGraph(frozen)) ||
      !CanInsert(*node, frozen, timestamp_us)) {
    return false;
  }
  auto const id = event.id();
  SharedSyncMessage message;
  message.node_id = node_id;
  message.packet_id = id;
  message.event_id = id;
  message.timestamp_us = timestamp_us;
  message.stamp = stamp;
  message.graph = std::move(frozen);
  SharedPendingPacket origin;
  origin.packet_id = id;
  origin.event_id = id;
  origin.stamp = stamp;
  if (!SerializeSharedSyncMessage(message, origin.bytes)) {
    return false;
  }
  InsertValidated(*node, std::move(event), timestamp_us);
  ReconcilePeers(*node);
  node->local_state->RememberLocalFrame(std::move(origin));
  // The payload is the immutable pre-Apply closure. A newly learned mutable
  // dependency must not arrive with post-Event state and be changed twice.
  if (!QueueLocalEvents(*node)) return false;
  if (checkpoint_policy_ && checkpoint_policy_->interval && checkpoint_policy_->publish_progress) {
    return CommitCheckpoint(node_id);
  }
  return PersistState();
}

bool SharedSyncRuntime::AdmitPeer(ae::ObjId node_id, Event::ptr join_event,
                                   std::string joining_endpoint,
                                   std::uint64_t timestamp_us) {
  auto node = FindNode(node_id);
  if (!membership_authority_.empty() && membership_authority_ != local_endpoint_) return false;
  if (failed_ || !node.is_valid() || !join_event.is_valid() ||
      !join_event.is_loaded() || join_event.domain() != &domain_ ||
      joining_endpoint.empty() || joining_endpoint == local_endpoint_ ||
      !IsTargetClass(*join_event, *node) ||
      FindRecord(*node, join_event.id()) != nullptr ||
      std::any_of(node->links.begin(), node->links.end(), [&](auto const& link) {
        return link->endpoint_uid == joining_endpoint;
      })) {
    return false;
  }
  SharedEventStamp stamp;
  if (!NextStamp(*node, local_endpoint_, join_event.id(), timestamp_us, stamp)) {
    return false;
  }
  timestamp_us = stamp.timestamp_us;
  SharedGraphSnapshot frozen_join;
  if (!CaptureSharedGraph(*join_event, frozen_join) ||
      (!event_origins_.empty() && !ValidateBoundGraph(frozen_join)) ||
      !CanInsert(*node, frozen_join, timestamp_us, joining_endpoint)) {
    return false;
  }
  auto const join_id = join_event.id();
  InsertValidated(*node, std::move(join_event), timestamp_us);
  ReconcilePeers(*node);
  SharedAdmissionPlan plan;
  plan.join_event_id = join_id;
  do {
    plan.snapshot_id = ae::ObjId::GenerateUnique();
  } while (!plan.snapshot_id.is_valid() || plan.snapshot_id == join_id);
  plan.host_endpoint = local_endpoint_;
  plan.joining_endpoint = std::move(joining_endpoint);
  plan.covered_events = CoveredIds(*node, node->local_state->stream_events,
                                    node->local_state->checkpoint_us);
  if (!InstallAdmission(*node, plan)) {
    return false;
  }

  SharedSyncMessage join;
  join.node_id = node_id;
  join.packet_id = join_id;
  join.event_id = join_id;
  join.timestamp_us = timestamp_us;
  join.stamp = stamp;
  join.graph = std::move(frozen_join);
  join.admission = plan;
  SharedPendingPacket origin;
  origin.packet_id = join_id;
  origin.event_id = join_id;
  origin.admission = plan;
  origin.stamp = stamp;
  if (!SerializeSharedSyncMessage(join, origin.bytes)) {
    return false;
  }
  node->local_state->RememberLocalFrame(std::move(origin));

  SharedSyncMessage initial;
  initial.kind = SharedSyncKind::InitialState;
  initial.node_id = node_id;
  initial.packet_id = plan.snapshot_id;
  initial.covered_events = plan.covered_events;
  initial.admission = plan;
  initial.checkpoint_us = node->local_state->checkpoint_us;
  initial.stream_events = node->local_state->stream_events;
  if (!CaptureSharedGraph(*node, initial.graph)) {
    return false;
  }
  SharedPendingPacket pending;
  pending.packet_id = plan.snapshot_id;
  pending.initial = true;
  pending.covered_events = plan.covered_events;
  pending.admission = plan;
  if (!SerializeSharedSyncMessage(initial, pending.bytes)) {
    return false;
  }
  FindPeer(*node, plan.joining_endpoint)->QueuePacket(std::move(pending));
  return QueueLocalEvents(*node) && PersistState();
}

bool SharedSyncRuntime::PublishProgress(ae::ObjId node_id,
                                        std::uint64_t through_timestamp_us) {
  auto node = FindNode(node_id);
  return !failed_ && node.is_valid() && !CheckpointsDisabled() &&
         StageProgress(*node, through_timestamp_us) && PersistState();
}

bool SharedSyncRuntime::StageProgress(SharedNode& node, std::uint64_t through_timestamp_us) {
  SharedProgressMarker marker;
  marker.marker_id = ae::ObjId::GenerateUnique();
  marker.author_uid = local_endpoint_;
  marker.members = Members(node);
  for (auto const& member : marker.members) {
    marker.received.push_back(node.local_state->ReceivedPrefix(member));
  }
  auto floor = std::max(node.local_state->timestamp_floor, node.local_state->checkpoint_us);
  for (auto const id : node.local_state->local_events) {
    if (auto const* record = FindRecord(node, id)) {
      floor = std::max(floor, record->order.timestamp_us);
    }
  }
  auto const own = node.local_state->ReceivedPrefix(local_endpoint_);
  floor = std::max(floor, own.timestamp_us);
  if (auto const* previous = node.local_state->FindProgress(local_endpoint_)) {
    floor = std::max(floor, previous->through_timestamp_us);
  }
  marker.through_timestamp_us = through_timestamp_us == 0
      ? std::max(SystemUtcMicros(), floor) : through_timestamp_us;
  if (marker.through_timestamp_us < floor || !marker.is_valid()) { return false; }
  SharedSyncMessage message;
  message.kind = SharedSyncKind::Progress;
  message.node_id = node.obj_id;
  message.packet_id = marker.marker_id;
  message.event_id = marker.marker_id;
  message.progress = marker;
  SharedPendingPacket packet;
  packet.packet_id = marker.marker_id;
  packet.event_id = marker.marker_id;
  packet.progress = true;
  if (!SerializeSharedSyncMessage(message, packet.bytes)) { return false; }
  node.local_state->RememberProgress(std::move(marker));
  for (auto const& peer : node.local_state->peers) {
    // A refreshed report dominates this author's previous report. Keep one
    // outgoing obligation per recipient, without ACK-on-ACK chains.
    auto const previous = peer->pending_packets;
    for (auto const& old : previous) {
      if (old.progress) {
        peer->CompletePacket(old.packet_id);
        link_.ForgetIdentified(peer->link->endpoint_uid, TransportIdentity(node.obj_id, old.packet_id));
        next_send_.erase(RetryKey{node.obj_id, peer->link->endpoint_uid, old.packet_id});
      }
    }
    peer->QueuePacket(packet);
  }
  return true;
}

bool SharedSyncRuntime::CompactConfirmed(ae::ObjId node_id) {
  auto node = FindNode(node_id);
  return !failed_ && node.is_valid() && !CheckpointsDisabled() &&
         StageCompaction(*node) && PersistState();
}

bool SharedSyncRuntime::StageCompaction(SharedNode& node) {
  auto const members = Members(node);
  if (members.empty() || std::adjacent_find(members.begin(), members.end()) !=
                             members.end()) { return false; }
  auto through = std::numeric_limits<std::uint64_t>::max();
  for (auto const& member : members) {
    auto const* marker = node.local_state->FindProgress(member);
    if (marker == nullptr || marker->members != members) { return false; }
    auto const* own = Receipt(*marker, member);
    if (own == nullptr || node.local_state->ReceivedPrefix(member).index < own->index) {
      return false;
    }
    through = std::min(through, marker->through_timestamp_us);
  }
  if (through <= node.local_state->checkpoint_us) { return false; }
  for (auto const& record : node.journal) {
    if (record.order.timestamp_us <= through &&
        node.local_state->FindStreamEvent(record.event.id()) == nullptr) {
      return false;  // Legacy unstamped history has no all-author proof.
    }
  }
  for (auto const& author : members) {
    std::uint64_t required = 0;
    for (auto const& stamp : node.local_state->stream_events) {
      if (stamp.author_uid == author && stamp.timestamp_us <= through) {
        required = std::max(required, stamp.index);
      }
    }
    if (node.local_state->ReceivedPrefix(author).index < required) { return false; }
    for (auto const& member : members) {
      auto const* report = node.local_state->FindProgress(member);
      auto const* receipt = Receipt(*report, author);
      if (receipt == nullptr || receipt->index < required) { return false; }
    }
  }
  auto const before = node.local_state->checkpoint_us;
  auto const actual = node.CompactConfirmedPrefix(through);
  if (actual <= before) { return false; }
  for (auto it = next_send_.begin(); it != next_send_.end();) {
    if (std::get<0>(it->first) == node.obj_id) {
      auto peer = FindPeer(node, std::get<1>(it->first));
      if (!peer.is_valid() || !peer->FindPending(std::get<2>(it->first))) {
        it = next_send_.erase(it); continue;
      }
    }
    ++it;
  }
  return true;
}

void SharedSyncRuntime::Service(std::uint64_t now_us) {
  assert(now_us >= now_us_);
  now_us_ = now_us;
  service_started_ = true;
  if (failed_ || !ServiceCheckpoints(now_us)) return;
  ServiceResume(now_us);
  if (failed_) return;
  // A long fragmented write may occupy the transport when peer data arrives.
  // Give replies for persisted state the next slot before retrying our data.
  // Copy keys: Send can call this runtime synchronously. A newer reply with
  // the same key wins if the older attempt is refused.
  std::vector<RetryKey> ack_keys;
  ack_keys.reserve(deferred_acks_.size());
  for (auto const& [key, bytes] : deferred_acks_) {
    (void)bytes;
    ack_keys.push_back(key);
  }
  for (auto const& key : ack_keys) {
    auto found = deferred_acks_.find(key);
    if (found == deferred_acks_.end() ||
        link_.Availability(std::get<1>(key)) == LinkAvailability::Offline) {
      continue;
    }
    auto bytes = std::move(found->second);
    deferred_acks_.erase(found);
    if (!link_.SendTransient(std::get<1>(key), bytes) &&
        deferred_acks_.size() < kMaxDeferredAcks) {
      deferred_acks_.try_emplace(key, std::move(bytes));
    }
    if (failed_) {
      return;
    }
  }
  for (auto const& [node_id, node] : nodes_) {
    for (auto const& peer : node->local_state->peers) {
      auto const endpoint = peer->link->endpoint_uid;
      if (link_.Availability(endpoint) == LinkAvailability::Offline) {
        continue;
      }
      // Copy before Send: an IByteLink implementation may synchronously ACK.
      auto packets = peer->pending_packets;
      // A bounded transport may accept only one message at a time. An early
      // Event cannot be ACKed before bootstrap, so its retries must not starve
      // the InitialState that enables its recipient to make progress.
      auto const send_priority = [&](auto const& packet) {
        if (packet.initial) return 0;
        // A receiver cannot apply a new member's events until the authority's
        // Join arrives. In particular, a fresh progress report must not take
        // the only transport slot ahead of a retried Join.
        if (packet.admission.is_valid() && !packet.coverage_notice) return 1;
        if (packet.progress) return 4;
        return next_send_.contains(RetryKey{node_id, endpoint, packet.packet_id}) ? 3 : 2;
      };
      // A slow stream write can outlive the application ACK timeout. Let a
      // fresh Event use the next available slot before retransmitting the one
      // that just occupied it.
      std::stable_sort(packets.begin(), packets.end(), [&](auto const& a, auto const& b) {
        return send_priority(a) < send_priority(b);
      });
      for (auto const& pending : packets) {
        // A synchronous cumulative ACK can complete several copied entries.
        if (peer->FindPending(pending.packet_id) == nullptr) {
          continue;
        }
        RetryKey key{node_id, endpoint, pending.packet_id};
        auto const scheduled = next_send_.find(key);
        if (scheduled != next_send_.end() && now_us < scheduled->second) {
          continue;
        }
        bool const retry = scheduled != next_send_.end();
        auto const previous = retry ? scheduled->second : 0;
        // A full graph may be in flight while its much smaller durable ACK
        // is on the way back. Give new membership and events room to pass.
        auto interval = retry_interval_us_;
        if (pending.initial && retry) {
          auto const state = recovery_peers_.find({node_id, endpoint});
          if (state != recovery_peers_.end())
            interval = std::max(interval, state->second.initial_retry_interval_us);
        }
        next_send_[key] = RetryDeadline(now_us, interval);
        // A local queue refusal transmitted nothing: it must not consume the
        // peer's ACK timeout. Retry admission on the next Service turn. Set
        // the tentative deadline before Send so a synchronous ACK can erase
        // it without a later assignment resurrecting a completed packet.
        bool const sent = link_.SendIdentified(
            endpoint, TransportIdentity(node_id, pending.packet_id), pending.bytes);
        if (!sent) {
          if (retry) next_send_[key] = previous;
          else next_send_.erase(key);
        }
        if (failed_) {
          return;
        }
      }
    }
  }
}

void SharedSyncRuntime::OnBytes(std::string const& source,
                                std::vector<std::uint8_t> const& bytes) {
  if (failed_) {
    return;
  }
  SharedSyncMessage message;
  bool accepted = false;
  if (DeserializeSharedSyncMessage(bytes, message) && source != local_endpoint_) {
    switch (message.kind) {
      case SharedSyncKind::InitialState: accepted = OnInitial(source, message); break;
      case SharedSyncKind::Event: accepted = OnEvent(source, message, bytes); break;
      case SharedSyncKind::Ack: accepted = OnAck(source, message); break;
      case SharedSyncKind::CoverageReceipt: accepted = OnCoverage(source, message); break;
      case SharedSyncKind::Progress: accepted = OnProgress(source, message); break;
      default: accepted = OnRecovery(source, message); break;
    }
  }
  if (!accepted) {
    ++rejected_messages_;
  }
}

bool SharedSyncRuntime::OnInitial(std::string const& source,
                                   SharedSyncMessage const& message) {
  auto existing = FindNode(message.node_id);
  if (existing.is_valid()) {
    auto peer = FindPeer(*existing, source);
    if (!peer.is_valid() || !peer->HasReceivedInitial(message.packet_id)) {
      return false;  // Never overwrite a live root with a second snapshot.
    }
    SendAck(source, message);
    return true;
  }
  auto const expectation = expected_.find(message.node_id);
  if (expectation == expected_.end() || expectation->second.source != source ||
      (HasAdmission(message.admission) &&
       (message.admission.host_endpoint != source ||
        message.admission.joining_endpoint != local_endpoint_)) ||
      !ValidateSharedGraphSnapshot(message.graph,
                                    expectation->second.class_id, event_origins_)) {
    return false;
  }
  // Check topology and exact frozen coverage in an independent native Domain.
  ae::RamDomainStorage checked;
  checked.state = message.graph.layers;
  ae::Domain checking{checked};
  ae::DomainGraph graph{&checking, ae::GraphSerializationScope::NetworkShared};
  auto root = graph.LoadRoot(message.node_id);
  if (!root || ae::Registry::GetRegistry().GenerationDistance(
                   SharedNode::kClassId, root->GetClassId()) < 0) {
    return false;
  }
  auto* candidate = root.as<SharedNode>();
  auto const covered = message.minor >= 3
      ? CoveredIds(*candidate, message.stream_events, message.checkpoint_us)
      : JournalIds(*candidate);
  if (covered != message.covered_events ||
      !ValidateSnapshotStreams(*candidate, message.stream_events,
                                message.checkpoint_us)) {
    return false;
  }
  auto const has_endpoint = [&](std::string const& endpoint) {
    return std::any_of(candidate->links.begin(), candidate->links.end(),
        [&](auto const& descriptor) { return descriptor->endpoint_uid == endpoint; });
  };
  if (!has_endpoint(local_endpoint_) || !has_endpoint(source)) {
    return false;
  }
  // An expectation authorizes a new root, not adoption of an unrelated local
  // object with a coincident ID, even when its native class happens to match.
  if (domain_.Find(message.node_id) || !storage_.Enumerate(message.node_id).empty()) {
    return false;
  }
  ae::Ptr<ae::Obj> imported;
  if (!ImportSharedGraphNewObjects(message.graph, domain_, storage_, imported, event_origins_)) {
    return false;
  }
  SharedNode::ptr node{&domain_, message.node_id, {}, imported};
  InitializeLocalState(*node);
  RegisterNode(node);
  for (auto const& stamp : message.stream_events) {
    node->local_state->RememberStreamEvent(stamp);
  }
  if (message.checkpoint_us != 0) {
    node->local_state->PruneHistory(message.checkpoint_us);
  }
  auto peer = FindPeer(*node, source);
  peer->RememberInitial(message.packet_id, message.covered_events);
  auto attach = expectation->second.attach;
  attach(node);
  expected_.erase(message.node_id);
  if (!PersistState()) {
    return false;
  }
  if (recoverable_delivery_ && !CheckpointsDisabled()) {
    saved_prefixes_.insert_or_assign(node.id(), CaptureSavedPrefixes(*node));
  }
  SendAck(source, message);
  return true;
}

bool SharedSyncRuntime::OnEvent(std::string const& source,
                                 SharedSyncMessage const& message,
                                 std::vector<std::uint8_t> const& bytes) {
  auto node = FindNode(message.node_id);
  // Before initial state (or a missing dependency) no success ACK is sent.
  // The sender's durable pending packet is retried after the prerequisite.
  if (!node.is_valid() || !FindPeer(*node, source).is_valid() ||
      !ValidateSharedGraphSnapshot(message.graph, Event::kClassId, event_origins_)) {
    return false;
  }
  bool const sequenced = message.minor >= 2;
  if (sequenced && !node->local_state->CanRememberStamp(message.stamp)) {
    return false;
  }
  auto const& author = sequenced ? message.stamp.author_uid : source;
  auto const& layers = *message.graph.layers.at(message.graph.root_id);
  if (layers.contains(RemoveSharedLinkEvent::kClassId) &&
      (membership_authority_ != source || author != source)) return false;
  if (!membership_authority_.empty() && (HasAdmission(message.admission) ||
      layers.contains(AddSharedLinkEvent::kClassId)) && membership_authority_ != source)
    return false;
  bool const relay_allowed = RelayAllowed(*node, message);
  bool const relayed = author != source;
  if (relayed && (!relay_allowed || !FindPeer(*node, author).is_valid())) {
    return false;
  }
  // A participant can relay an exact Event we already authenticated. Only
  // a designated relay may introduce a previously missing Event on behalf
  // of a different author.
  bool const from_untrusted_relay = relayed && !RelayAllowed(*node, message, source);
  bool const forward = relay_allowed && !from_untrusted_relay;
  auto acknowledge = [&](bool changed = false) { return AcknowledgeEvent(source, message, changed); };
  if (message.timestamp_us <= node->local_state->checkpoint_us) {
    auto const* retired = node->local_state->FindStreamEvent(message.event_id);
    if (!sequenced || retired == nullptr || *retired != message.stamp ||
        from_untrusted_relay) {
      return false;
    }
    // The immutable small stamp remains after payload retirement. Re-ACK an
    // exact retired identity without replaying it or importing old dependencies.
    return acknowledge();
  }
  if (auto const* promise = node->local_state->FindProgress(author)) {
    if (message.timestamp_us <= promise->through_timestamp_us &&
        node->local_state->FindStreamEvent(message.event_id) == nullptr) {
      return false;  // An accepted marker promised no unknown earlier Event.
    }
  }
  if (!sequenced && node->local_state->FindStreamEvent(message.event_id)) {
    return false;  // Indexed data cannot silently fall back to a legacy ACK.
  }
  auto const& plan = message.admission;
  if (HasAdmission(plan)) {
    if (plan.host_endpoint != source || plan.joining_endpoint == local_endpoint_) {
      return false;
    }
    auto joining = FindPeer(*node, plan.joining_endpoint);
    if (joining.is_valid() && joining->admission.is_valid() &&
        joining->admission != plan) {
      return false;
    }
    // A newly discovered peer may need older origins after their previous
    // destination ACKed them. Require the retained pre-Apply frame, never
    // regenerate it from newer dependencies after accepting the Join.
    for (auto const id : node->local_state->local_events) {
      if (!Includes(plan.covered_events, id) &&
          node->local_state->FindLocalFrame(id) == nullptr) {
        return false;
      }
    }
  }
  auto const* known = FindRecord(*node, message.event_id);
  if (from_untrusted_relay && known == nullptr) {
    return false;
  }
  if (known != nullptr) {
    if (known->order.timestamp_us != message.timestamp_us) {
      return false;
    }
    SharedGraphSnapshot known_graph;
    if (!CaptureSharedGraph(*known->event, known_graph) ||
        known_graph.layers.find(message.event_id) == known_graph.layers.end() ||
        known_graph.layers.find(message.event_id)->second !=
            message.graph.layers.find(message.event_id)->second) {
      return false;  // Identity is not permission to ACK different Event data.
    }
    if (from_untrusted_relay) {
      auto const* stamp = node->local_state->FindStreamEvent(message.event_id);
      return stamp != nullptr && *stamp == message.stamp &&
             (HasFrozenRelay(*node, message, bytes) ||
              known_graph.layers == message.graph.layers) &&
             acknowledge();
    }
    if (HasAdmission(plan)) {
      ReconcilePeers(*node);
      if (!InstallAdmission(*node, plan) || !QueueLocalEvents(*node)) {
        return false;
      }
    }
    bool const new_stamp = sequenced && !node->local_state->FindStreamEvent(message.event_id);
    if (sequenced) {
      node->local_state->RememberStreamEvent(message.stamp);
    }
    // Do not re-forward a duplicate with altered dependency layers. The
    // original receipt can still be acknowledged by the ordinary path.
    if (forward && (HasFrozenRelay(*node, message, bytes) ||
                    known_graph.layers == message.graph.layers)) {
      QueueRelayedEvent(*node, source, message, bytes);
    }
    // The receipt still distinguishes a working entry from a saved one.
    return acknowledge(new_stamp);
  }
  if (!CanInsert(*node, message.graph, message.timestamp_us,
                   HasAdmission(plan) ? plan.joining_endpoint : std::string{})) {
    return false;
  }
  ae::Ptr<ae::Obj> imported;
  if (!ImportSharedGraphNewObjects(message.graph, domain_, storage_, imported, event_origins_)) {
    return false;
  }
  Event::ptr event{&domain_, message.event_id, {}, imported};
  InsertValidated(*node, std::move(event), message.timestamp_us);
  if (sequenced) {
    node->local_state->RememberStreamEvent(message.stamp);
  }
  ReconcilePeers(*node);
  if (HasAdmission(plan)) {
    // Install suppression BEFORE queueing uncovered own Events.
    if (!InstallAdmission(*node, plan) || !QueueLocalEvents(*node)) {
      failed_ = true;
      return false;
    }
  }
  // Stage forwarding in the same native graph as receipt of the original.
  if (forward) {
    QueueRelayedEvent(*node, source, message, bytes);
  }
  return acknowledge(true);
}

bool SharedSyncRuntime::AcknowledgeEvent(std::string const& source,
                                         SharedSyncMessage const& message, bool changed) {
  auto const state = recovery_peers_.find({message.node_id, source});
  bool const ready = state != recovery_peers_.end() && state->second.receiving_ready;
  bool const admission = HasAdmission(message.admission);
  if (CheckpointsDisabled()) {
    // Admission still updates the working graph. Its cumulative Event ACK
    // would also certify preceding ordinary events, so use only a fast ACK.
    if (admission && !PersistState()) return false;
    if (ready && message.minor >= 2) {
      SendRecovery(source, message.node_id, SharedSyncKind::FastAck,
                   {state->second.receiving.id, message.packet_id});
    }
    return true;
  }
  if (message.minor < 2 || admission || (!ready && !checkpoint_policy_)) {
    if (!PersistState()) return false;
    SendAck(source, message);
    return true;
  }

  auto const& prefixes = saved_prefixes_.at(message.node_id);
  auto const saved = std::find_if(prefixes.begin(), prefixes.end(), [&](auto const& cursor) {
    return cursor.author_uid == message.stamp.author_uid && cursor.index >= message.stamp.index;
  });
  if (saved != prefixes.end()) {
    // Reissue a durable ACK if a Saved frame was lost. Use the event's exact
    // boundary even if we saved more events than this sender has seen.
    SharedStreamCursor const cursor{message.stamp.author_uid, message.stamp.index,
                                    message.stamp.timestamp_us};
    SendAck(source, message, &cursor);
    return true;
  }

  if (changed && checkpoint_policy_ && checkpoint_policy_->interval) {
    auto const interval = static_cast<std::uint64_t>(checkpoint_policy_->interval->count());
    if (interval == 0) {
      if (!CommitCheckpoint(message.node_id)) return false;
      if (!ready) SendAck(source, message);
      return true;
    }
    auto const deadline = service_started_
        ? std::optional{RetryDeadline(now_us_, interval)} : std::nullopt;
    checkpoint_deadlines_.try_emplace(message.node_id, deadline);
  }
  if (ready) {
    SendRecovery(source, message.node_id, SharedSyncKind::FastAck,
                 {state->second.receiving.id, message.packet_id});
  }
  return true;
}

bool SharedSyncRuntime::ApplySaved(SharedNode const& node, SharedPeerState& peer,
                                   std::vector<SharedStreamCursor> const& prefixes) {
  if (checkpoint_deadlines_.contains(node.obj_id)) return true;
  std::map<std::string, SharedStreamCursor const*> known;
  for (auto const& cursor : prefixes) {
    auto const* boundary = node.local_state->FindStreamIndex(cursor.author_uid, cursor.index);
    if (boundary && boundary->timestamp_us == cursor.timestamp_us) {
      known.emplace(cursor.author_uid, &cursor);
    }
  }
  std::vector<ae::ObjId> complete;
  for (auto const& packet : peer.pending_packets) {
    if (packet.initial || packet.coverage_notice || packet.progress || !packet.stamp.is_valid()) {
      continue;
    }
    auto const found = known.find(packet.stamp.author_uid);
    if (found != known.end() && packet.stamp.index <= found->second->index) {
      complete.push_back(packet.packet_id);
    }
  }
  if (complete.empty()) return true;
  for (auto const packet_id : complete) {
    peer.CompletePacket(packet_id);
    link_.ForgetIdentified(peer.link->endpoint_uid, TransportIdentity(node.obj_id, packet_id));
    next_send_.erase(RetryKey{node.obj_id, peer.link->endpoint_uid, packet_id});
  }
  auto const local = known.find(local_endpoint_);
  if (local != known.end()) peer.ConfirmPrefix(*local->second);
  return PersistState();
}

bool SharedSyncRuntime::OnRecovery(std::string const& source,
                                    SharedSyncMessage const& message) {
  if (!recoverable_delivery_) return false;
  auto node = FindNode(message.node_id);
  if (!node.is_valid()) return false;
  auto peer = FindPeer(*node, source);
  if (!peer.is_valid()) return false;
  auto& state = recovery_peers_[{message.node_id, source}];
  auto const reply = [&](SharedSyncKind kind, SessionToken token,
                         std::vector<SharedStreamCursor> const& prefixes = {}) {
    SendRecovery(source, message.node_id, kind, token, prefixes);
  };

  switch (message.kind) {
    case SharedSyncKind::Resume:
      if (state.sending.id == message.session_id) {
        reply(SharedSyncKind::ResumeChallenge, state.sending);
        return true;
      }
      if (state.proposed.id != message.session_id) {
        state.proposed = {message.session_id, ae::ObjId::GenerateUnique()};
      }
      reply(SharedSyncKind::ResumeChallenge, state.proposed);
      return true;

    case SharedSyncKind::ResumeChallenge:
      if (state.receiving.id == message.session_id &&
          (!state.receiving_ready || state.receiving.challenge != message.packet_id)) {
        state.receiving = {message.session_id, message.packet_id};
        state.receiving_ready = false;
        state.next_resume = RetryDeadline(now_us_, retry_interval_us_);
        reply(SharedSyncKind::ResumeConfirm, state.receiving, saved_prefixes_.at(message.node_id));
      }
      return true;

    case SharedSyncKind::ResumeConfirm:
      if (state.proposed.id == message.session_id && state.proposed.challenge == message.packet_id) {
        if (!ApplySaved(*node, *peer, message.saved_prefixes)) return false;
        // A new session advertises the receiver's actual checkpoint. A receipt
        // from an earlier session cannot suppress replay above that checkpoint.
        bool replay_queued = false;
        for (auto const& saved_stamp : node->local_state->stream_events) {
          auto const* stamp = &saved_stamp;
          auto const id = stamp->event_id;
          bool const retired = stamp->timestamp_us <= node->local_state->checkpoint_us;
          if (stamp->author_uid == source || peer->FindPending(id)) continue;
          auto const covered = std::any_of(message.saved_prefixes.begin(), message.saved_prefixes.end(),
              [&](auto const& cursor) {
                if (cursor.author_uid != stamp->author_uid || cursor.index < stamp->index) return false;
                auto const* boundary = node->local_state->FindStreamIndex(cursor.author_uid, cursor.index);
                return boundary && boundary->timestamp_us == cursor.timestamp_us;
              });
          if (covered) continue;
          if (!retired && stamp->author_uid == local_endpoint_) {
            auto const* saved = node->local_state->FindLocalFrame(id);
            if (!saved || peer->FindPending(saved->packet_id)) continue;
            peer->QueuePacket(*saved);
          } else {
            SharedSyncMessage event;
            event.node_id = message.node_id;
            event.packet_id = id;
            event.event_id = id;
            event.timestamp_us = stamp->timestamp_us;
            event.stamp = *stamp;
            auto const* record = FindRecord(*node, id);
            if (record ? !CaptureSharedGraph(*record->event, event.graph)
                       : !retired_replay_ || !retired_replay_(*node, event)) continue;
            if (!RelayAllowed(*node, event, local_endpoint_) ||
                (!event_origins_.empty() && !ValidateBoundGraph(event.graph))) continue;
            SharedPendingPacket packet;
            packet.packet_id = id;
            packet.event_id = id;
            packet.stamp = *stamp;
            if (!SerializeSharedSyncMessage(event, packet.bytes)) return false;
            peer->QueuePacket(std::move(packet));
          }
          replay_queued = true;
        }
        if (replay_queued && !PersistState()) return false;
        state.sending = state.proposed;
        state.proposed = {};
        std::erase_if(next_send_, [&](auto const& item) {
          return std::get<0>(item.first) == message.node_id && std::get<1>(item.first) == source;
        });
      }
      if (state.sending.id == message.session_id && state.sending.challenge == message.packet_id) {
        reply(SharedSyncKind::ResumeReady, state.sending);
      }
      return true;

    case SharedSyncKind::ResumeReady:
      if (state.receiving.id == message.session_id && state.receiving.challenge == message.packet_id) {
        state.receiving_ready = true;
      }
      return true;

    case SharedSyncKind::FastAck: {
      auto const* pending = peer->FindPending(message.packet_id);
      if (!pending || !pending->stamp.is_valid() || pending->event_id != message.packet_id ||
          pending->initial || pending->coverage_notice || pending->progress) {
        return true;
      }
      if (state.sending.id != message.session_id) {
        // A restored sender has its frozen packet but no remembered receiver
        // session. Prove the receiver is still alive before honoring its ACK.
        if (!state.sending.id.is_valid()) {
          if (!state.proposed.id.is_valid()) {
            state.proposed = {message.session_id, ae::ObjId::GenerateUnique()};
          }
          if (state.proposed.id == message.session_id) {
            reply(SharedSyncKind::ResumeChallenge, state.proposed);
          }
        }
        return true;
      }
      // Keep the native packet queued. A finite pause also handles a lost
      // Saved frame or a receiver that never comes back to open a new session.
      auto const max = std::numeric_limits<std::uint64_t>::max();
      auto const pause = retry_interval_us_ > max / kFastAckRetryIntervals
          ? max : retry_interval_us_ * kFastAckRetryIntervals;
      next_send_[RetryKey{message.node_id, source, message.packet_id}] = RetryDeadline(now_us_, pause);
      return true;
    }

    case SharedSyncKind::Saved:
      return state.sending.id != message.session_id || ApplySaved(*node, *peer, message.saved_prefixes);

    default:
      return false;
  }
}

bool SharedSyncRuntime::OnRelayAck(
    SharedNode& node, SharedPeerState& peer, std::string const& source,
    SharedSyncMessage const& message) {
  auto const* pending = peer.FindPending(message.packet_id);
  SharedSyncMessage packet;
  if (!relay_policy_ || pending == nullptr || pending->event_id != message.event_id ||
      pending->stamp != message.stamp ||
      !DeserializeSharedSyncMessage(pending->bytes, packet) ||
      packet.node_id != message.node_id || packet.packet_id != message.packet_id ||
      packet.stamp != message.stamp || !RelayAllowed(node, packet)) {
    return false;
  }
  // A relay ACK confirms this persisted packet, not our own author prefix.
  peer.CompletePacket(message.packet_id);
  link_.ForgetIdentified(source, TransportIdentity(message.node_id, message.packet_id));
  next_send_.erase(RetryKey{message.node_id, source, message.packet_id});
  return PersistState();
}

bool SharedSyncRuntime::OnAck(std::string const& source,
                               SharedSyncMessage const& message) {
  auto node = FindNode(message.node_id);
  if (!node.is_valid()) {
    return false;
  }
  auto peer = FindPeer(*node, source);
  if (!peer.is_valid()) {
    return false;
  }
  // The sender retries this packet if its bookkeeping ACK is dropped. Keep
  // that write from committing an unrelated timed receipt ahead of schedule.
  if (checkpoint_deadlines_.contains(node.id())) return true;
  if (message.minor >= 2 &&
      message.acknowledged_kind == SharedSyncKind::Event) {
    auto const& stamp = message.stamp;
    if (stamp.author_uid != local_endpoint_) {
      return OnRelayAck(*node, *peer, source, message);
    }
    auto const& prefix = message.received_prefix;
    auto const* origin = node->local_state->FindLocalFrame(message.event_id);
    auto const* known = node->local_state->FindStreamEvent(message.event_id);
    bool const retired = known != nullptr && *known == stamp &&
                         stamp.timestamp_us <= node->local_state->checkpoint_us;
    if ((!retired && (origin == nullptr || origin->stamp != stamp ||
                       origin->packet_id != message.packet_id)) ||
        prefix.author_uid != local_endpoint_) {
      return false;
    }
    if (prefix.index == 0) {
      return true;  // Durable sparse receipt, not confirmation past a hole.
    }
    auto const* boundary = node->local_state->FindStreamIndex(
        local_endpoint_, prefix.index);
    if (boundary == nullptr || boundary->timestamp_us != prefix.timestamp_us) {
      return false;
    }
    // Copy before completing: each local completion removes its pending slot.
    auto const pending = peer->pending_packets;
    for (auto const& packet : pending) {
      if (!packet.initial && !packet.coverage_notice && !packet.progress &&
          packet.stamp.is_valid() &&
          packet.stamp.author_uid == local_endpoint_ &&
          packet.stamp.index <= prefix.index) {
        peer->CompletePacket(packet.packet_id);
        link_.ForgetIdentified(source, TransportIdentity(message.node_id, packet.packet_id));
        next_send_.erase(RetryKey{message.node_id, source, packet.packet_id});
      }
    }
    peer->ConfirmPrefix(prefix);
    return PersistState();
  }
  auto const* pending = peer->FindPending(message.packet_id);
  if (pending == nullptr) {
    return true;  // Delayed duplicate ACK has no state transition.
  }
  auto const expected_kind = pending->initial ? SharedSyncKind::InitialState
      : pending->coverage_notice ? SharedSyncKind::CoverageReceipt
      : pending->progress ? SharedSyncKind::Progress
                                 : SharedSyncKind::Event;
  if (message.acknowledged_kind != expected_kind ||
      message.event_id != pending->event_id ||
      (expected_kind == SharedSyncKind::Event && pending->stamp.is_valid())) {
    return false;
  }
  auto const admission = pending->admission;
  bool const initial_admission = pending->initial && HasAdmission(admission);
  peer->CompletePacket(message.packet_id);
  link_.ForgetIdentified(source, TransportIdentity(message.node_id, message.packet_id));
  next_send_.erase(RetryKey{message.node_id, source, message.packet_id});
  // Completion and reliable dissemination form one persistent transition. A
  // crash after this save restores both the confirmed B state and notices.
  if (initial_admission && !QueueCoverageReceipts(*node, admission)) {
    failed_ = true;
    return false;
  }
  return PersistState();
}

bool SharedSyncRuntime::OnCoverage(std::string const& source,
                                    SharedSyncMessage const& message) {
  auto node = FindNode(message.node_id);
  auto const& plan = message.admission;
  auto const* retired = node.is_valid()
      ? node->local_state->FindStreamEvent(plan.join_event_id) : nullptr;
  if (!node.is_valid() || source != plan.host_endpoint ||
      !FindPeer(*node, source).is_valid() ||
      (FindRecord(*node, plan.join_event_id) == nullptr &&
       (retired == nullptr ||
        retired->timestamp_us > node->local_state->checkpoint_us))) {
    return false;
  }
  auto joining = FindPeer(*node, plan.joining_endpoint);
  if (!joining.is_valid() || joining->admission != plan) {
    return false;  // Receipt overtook Join: durable host retry will deliver it.
  }
  joining->ConfirmAdmission(plan);
  if (!PersistState()) {
    return false;
  }
  SendAck(source, message);
  return true;
}

bool SharedSyncRuntime::OnProgress(std::string const& source,
                                    SharedSyncMessage const& message) {
  auto node = FindNode(message.node_id);
  auto const& marker = message.progress;
  if (!node.is_valid() || marker.author_uid != source ||
      !FindPeer(*node, source).is_valid() || marker.members != Members(*node)) {
    return false;
  }
  if (checkpoint_deadlines_.contains(node.id())) return true;
  for (auto const& receipt : marker.received) {
    if (node->local_state->ReceivedPrefix(receipt.author_uid).index < receipt.index) {
      return false;  // The report overtook data; retain sender's retry obligation.
    }
    if (receipt.index != 0) {
      auto const* boundary = node->local_state->FindStreamIndex(
          receipt.author_uid, receipt.index);
      if (boundary == nullptr || boundary->timestamp_us != receipt.timestamp_us) {
        return false;
      }
    }
  }
  auto const* own = Receipt(marker, source);
  assert(own != nullptr);
  for (auto const& stamp : node->local_state->stream_events) {
    if (stamp.author_uid == source && stamp.index > own->index &&
        stamp.timestamp_us <= marker.through_timestamp_us) { return false; }
  }
  auto const* previous = node->local_state->FindProgress(source);
  if (previous != nullptr && previous->members == marker.members &&
      Dominates(*previous, marker)) {
    // A stale or duplicate report cannot overwrite stronger saved receipts.
  } else {
    if (previous != nullptr &&
        (marker.through_timestamp_us < previous->through_timestamp_us ||
         (previous->members == marker.members && !Dominates(marker, *previous)))) {
      return false;
    }
    if (previous == nullptr &&
        marker.through_timestamp_us < node->local_state->checkpoint_us) { return false; }
    node->local_state->RememberProgress(marker);
  }
  if (!PersistState()) { return false; }
  SendAck(source, message);
  return true;
}

void SharedSyncRuntime::SendAck(std::string const& destination,
                                SharedSyncMessage const& original,
                                SharedStreamCursor const* saved_prefix) {
  if (failed_ || link_.Availability(destination) == LinkAvailability::Offline) {
    return;
  }
  SharedSyncMessage ack;
  ack.major = original.major;
  ack.minor = original.minor;
  ack.kind = SharedSyncKind::Ack;
  ack.acknowledged_kind = original.kind;
  ack.node_id = original.node_id;
  ack.packet_id = original.packet_id;
  ack.event_id = original.event_id;
  if (original.kind == SharedSyncKind::Event && original.minor >= 2) {
    auto node = FindNode(original.node_id);
    assert(node.is_valid());
    ack.stamp = original.stamp;
    ack.received_prefix = saved_prefix ? *saved_prefix :
        node->local_state->ReceivedPrefix(original.stamp.author_uid);
  }
  std::vector<std::uint8_t> bytes;
  if (SerializeSharedSyncMessage(ack, bytes)) {
    RetryKey const key{ack.node_id, destination, ack.packet_id};
    if (link_.SendTransient(destination, bytes)) {
      deferred_acks_.erase(key);
    } else if (deferred_acks_.contains(key) ||
               deferred_acks_.size() < kMaxDeferredAcks) {
      deferred_acks_.insert_or_assign(key, std::move(bytes));
    }
  }
}

}  // namespace apptraverse
