#ifndef APPTRAVERSE_SHARED_SYNC_H_
#define APPTRAVERSE_SHARED_SYNC_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "apptraverse/byte_link.h"
#include "apptraverse/shared_graph.h"
#include "apptraverse/shared_node.h"

namespace apptraverse {

enum class SharedSyncKind : std::uint8_t {
  InitialState = 1,
  Event = 2,
  Ack = 3,
  CoverageReceipt = 4,
  Progress = 5,
  Resume = 6,
  ResumeChallenge = 7,
  ResumeConfirm = 8,
  ResumeReady = 9,
  FastAck = 10,
  Saved = 11
};

// The entire message, including native object layers, uses BinaryArchive.
// No opaque custom graph encoding is hidden inside the payload.
struct SharedSyncMessage {
  std::uint16_t major{1};
  std::uint16_t minor{3};
  SharedSyncKind kind{SharedSyncKind::Event};
  SharedSyncKind acknowledged_kind{SharedSyncKind::Event};
  ae::ObjId node_id;
  ae::ObjId packet_id;
  ae::ObjId event_id;
  std::uint64_t timestamp_us{0};
  SharedGraphSnapshot graph;
  std::vector<ae::ObjId> covered_events;
  SharedAdmissionPlan admission;
  // Event identity, snapshot receipt ledger, and cumulative Event ACK cursor.
  // These fields use the same native archive as the graph; no custom framing.
  SharedEventStamp stamp;
  std::vector<SharedEventStamp> stream_events;
  SharedStreamCursor received_prefix;
  SharedProgressMarker progress;
  std::uint64_t checkpoint_us{0};

  // Minor 4 control frames use a separate native archive tuple. In those
  // frames packet_id identifies a challenge or the event being acknowledged.
  ae::ObjId session_id;
  std::vector<SharedStreamCursor> saved_prefixes;

  AE_REFLECT_MEMBERS(major, minor, kind, acknowledged_kind, node_id, packet_id,
                     event_id, timestamp_us, graph, covered_events, admission,
                     stamp, stream_events, received_prefix, progress,
                     checkpoint_us)
};

bool SerializeSharedSyncMessage(SharedSyncMessage const& message,
                                std::vector<std::uint8_t>& bytes);
bool DeserializeSharedSyncMessage(std::vector<std::uint8_t> const& bytes,
                                  SharedSyncMessage& message);

struct SharedSyncCheckpointPolicy {
  // Disabled has no automatic checkpoint. Zero saves each newly accepted
  // indexed Event. A positive interval batches receipts from the first Event.
  std::optional<std::chrono::microseconds> interval;
  bool publish_progress{false};
};

// Model-thread runtime. Applications own their Domain/storage and persist the
// whole local Application graph in Persist. Incoming initial roots are attached
// by the explicit callback BEFORE Persist and BEFORE their ACK is emitted.
class SharedSyncRuntime {
 public:
  using Persist = std::function<bool()>;
  using AttachInitial = std::function<void(SharedNode::ptr)>;
  using RelayAuthority =
      std::function<std::string_view(SharedNode const&, SharedSyncMessage const&)>;
  using RelayPolicy = std::function<bool(SharedNode const&, SharedSyncMessage const&,
                                         std::optional<std::string_view> endpoint)>;
  using ImmutableRelayEvent =
      std::function<bool(Event const&, std::string_view author)>;

  SharedSyncRuntime(ae::Domain& domain, ae::IDomainStorage& storage,
                    IByteLink& link, std::string local_endpoint,
                    Persist persist, std::uint64_t retry_interval_us = 1000000);
  ~SharedSyncRuntime();
  SharedSyncRuntime(SharedSyncRuntime const&) = delete;
  SharedSyncRuntime& operator=(SharedSyncRuntime const&) = delete;

  // Both peers use the same authored S0 supply. The wire carries the lazy
  // origin ID. Only the receiving application's own constant can satisfy it.
  template <class T>
  bool BindEventPrefab(ae::ObjPtr<T> const& prefab, ae::RamDomainStorage const& backing) {
    static_assert(std::is_base_of_v<Event, T>);
    return prefab.domain() == &domain_ && BindEventOrigin(T::kClassId, prefab.id(), backing);
  }
  bool ValidateBoundGraph(SharedGraphSnapshot const& snapshot) const;

  // Applications may designate a trusted host for selected ordinary Events.
  // With no policy, only an Event's authenticated author can send it.
  void SetRelayAuthority(RelayAuthority authority);
  // With no endpoint, returns whether this Event may be relayed. With an
  // endpoint, returns whether that peer may introduce it for another author.
  void SetRelayPolicy(RelayPolicy policy);
  // Supply the graph of an immutable, compacted event from materialized
  // application state. Preserve the original event ID and stream stamp.
  using RetiredReplay = std::function<bool(SharedNode const&, SharedSyncMessage&)>;
  void SetRetiredReplay(RetiredReplay replay) { retired_replay_ = std::move(replay); }
  // Recover delivery obligations for retained events from before relaying.
  // The caller must affirm that the event and its dependencies are immutable.
  bool RecoverRetainedRelays(ae::ObjId node_id, ImmutableRelayEvent const& immutable);

  // Explicit bootstrap for fresh or imported shared roots. The local subtree
  // is prepared once, rather than reconstructed by shared replay or reconnect.
  static void InitializeLocalState(SharedNode& node);
  void RegisterNode(SharedNode::ptr node);
  void UnregisterNode(ae::ObjId node_id);
  SharedNode::ptr FindNode(ae::ObjId node_id) const;
  void ExpectInitialState(ae::ObjId node_id, std::string source_endpoint,
                          std::uint32_t expected_class_id,
                          AttachInitial attach);

  // These entry points persist frozen packets but do not send them. Service
  // drives actual transmission, enabling destruction after persist/before Send.
  // Explicit fresh-replica requests may replace a completed bootstrap with a
  // new frozen snapshot. An already pending initial packet remains unchanged.
  bool QueueInitialState(ae::ObjId node_id, std::string const& destination,
                         bool refresh_completed = false);
  // The application Join Event carries the participant's native graph. Its
  // Apply must introduce joining_endpoint in node.links. Join, snapshot and
  // delivery obligations are frozen/persisted before any transmission.
  bool AdmitPeer(ae::ObjId node_id, Event::ptr join_event,
                 std::string joining_endpoint, std::uint64_t timestamp_us = 0);
  // The application service authenticates membership changes. Only its
  // endpoint can introduce a removal. Unconfigured runtimes reject removals.
  void SetMembershipAuthority(std::string endpoint);
  // A receiver that has loaded its room can slow down redundant snapshots.
  // This hint never completes an outstanding delivery or delays events.
  void SetInitialRetryInterval(ae::ObjId node, std::string const& peer,
                               std::uint64_t interval_us);
  bool RemovePeer(ae::ObjId node_id, RemoveSharedLinkEvent::ptr event);
  // Explicit timestamps must strictly increase for this author and exceed the
  // adopted snapshot floor. Zero selects a durable-monotonic automatic time.
  bool CommitLocal(ae::ObjId node_id, Event::ptr event,
                   std::uint64_t timestamp_us = 0);

  // Opt in on both peers before registering nodes. Persist must commit the
  // ordinary native snapshot to stable storage before reporting success.
  void EnableRecoverableDelivery();
  // A configured disabled policy accepts ordinary Events without a durable
  // receipt for new data. Initial state and membership keep their own saves.
  bool EnableRecoverableDelivery(SharedSyncCheckpointPolicy policy);
  // Open a new receiver session using the registered snapshot or the latest
  // checkpoint. Call after restoring a node and when reopening a peer session.
  bool RequestResume(ae::ObjId node_id, std::string const& destination);
  // Save applied events and their native receipt ledger together, then publish
  // the saved prefixes. Applications choose when to checkpoint a batch.
  bool CommitCheckpoint(ae::ObjId node_id);
  // Persist a promise closing this author's past and broadcast durable receipt
  // evidence. Explicit refresh is allowed at the same time after new receipts.
  bool PublishProgress(ae::ObjId node_id,
                       std::uint64_t through_timestamp_us = 0);
  // Node-owned hold is opened only for a prefix proven closed and received by
  // every member. The native compactor may conservatively refuse that prefix.
  bool CompactConfirmed(ae::ObjId node_id);
  void Service(std::uint64_t now_us);
  bool failed() const { return failed_; }
  std::size_t rejected_messages() const { return rejected_messages_; }

 private:
  struct InitialExpectation {
    std::string source;
    std::uint32_t class_id;
    AttachInitial attach;
  };
  std::string membership_authority_;
  using RetryKey = std::tuple<ae::ObjId, std::string, ae::ObjId>;
  using PeerKey = std::pair<ae::ObjId, std::string>;

  struct SessionToken {
    ae::ObjId id;
    ae::ObjId challenge;
  };

  struct RecoveryPeer {
    SessionToken receiving;
    SessionToken sending;
    SessionToken proposed;
    std::uint64_t next_resume{0};
    std::uint64_t initial_retry_interval_us{};
    bool receiving_ready{false};
  };

  SharedPeerState::ptr FindPeer(SharedNode const& node,
                                std::string const& endpoint) const;
  bool PersistState();
  bool BindEventOrigin(std::uint32_t type, ae::ObjId id,
                       ae::RamDomainStorage const& backing);
  bool QueueLocalEvents(SharedNode& node);
  bool RelayAllowed(SharedNode const& node, SharedSyncMessage const& message,
                    std::optional<std::string_view> endpoint = std::nullopt) const;
  bool QueueRelayedEvent(SharedNode& node, std::string const& source,
                        SharedSyncMessage const& message,
                        std::vector<std::uint8_t> const& bytes);
  bool QueueCoverageReceipts(SharedNode& node, SharedAdmissionPlan const& plan);
  void ReconcilePeers(SharedNode& node);
  bool InstallAdmission(SharedNode& node, SharedAdmissionPlan const& plan);
  void OnBytes(std::string const& source,
               std::vector<std::uint8_t> const& bytes);
  bool OnInitial(std::string const& source, SharedSyncMessage const& message);
  bool OnEvent(std::string const& source, SharedSyncMessage const& message,
               std::vector<std::uint8_t> const& bytes);
  bool OnAck(std::string const& source, SharedSyncMessage const& message);
  bool OnRelayAck(SharedNode& node, SharedPeerState& peer,
                  std::string const& source, SharedSyncMessage const& message);
  bool OnCoverage(std::string const& source, SharedSyncMessage const& message);
  bool OnProgress(std::string const& source, SharedSyncMessage const& message);
  bool OnRecovery(std::string const& source, SharedSyncMessage const& message);
  bool ApplySaved(SharedNode const& node, SharedPeerState& peer,
                  std::vector<SharedStreamCursor> const& prefixes);
  bool AcknowledgeEvent(std::string const& source, SharedSyncMessage const& message,
                       bool changed);
  bool CheckpointsDisabled() const;
  bool CommitCheckpoints(std::span<ae::ObjId const> node_ids);
  bool StageProgress(SharedNode& node, std::uint64_t through_timestamp_us);
  bool StageCompaction(SharedNode& node);
  bool ServiceCheckpoints(std::uint64_t now_us);
  void ServiceResume(std::uint64_t now_us);
  void SendRecovery(std::string const& destination, ae::ObjId node_id,
                    SharedSyncKind kind, SessionToken token,
                    std::vector<SharedStreamCursor> const& prefixes = {});
  void SendAck(std::string const& destination,
               SharedSyncMessage const& original,
               SharedStreamCursor const* saved_prefix = nullptr);

  ae::Domain& domain_;
  ae::IDomainStorage& storage_;
  SharedEventOrigins event_origins_;
  IByteLink& link_;
  std::string local_endpoint_;
  Persist persist_;
  RelayPolicy relay_policy_;
  RetiredReplay retired_replay_;
  std::uint64_t retry_interval_us_;
  std::uint64_t now_us_{0};
  std::map<ae::ObjId, SharedNode::ptr> nodes_;
  std::map<ae::ObjId, InitialExpectation> expected_;
  std::map<RetryKey, std::uint64_t> next_send_;
  // Runtime-only replies for already persisted state. Flush before data so
  // simultaneous bounded/fragmented writes cannot starve each other's ACKs.
  // Losing this cache at restart is safe: the durable sender retries data.
  std::map<RetryKey, std::vector<std::uint8_t>> deferred_acks_;
  std::map<PeerKey, RecoveryPeer> recovery_peers_;
  std::map<ae::ObjId, std::vector<SharedStreamCursor>> saved_prefixes_;
  std::optional<SharedSyncCheckpointPolicy> checkpoint_policy_;
  std::map<ae::ObjId, std::optional<std::uint64_t>> checkpoint_deadlines_;
  bool service_started_{false};
  bool recoverable_delivery_{false};
  bool failed_{false};
  std::size_t rejected_messages_{0};
};

}  // namespace apptraverse

#endif  // APPTRAVERSE_SHARED_SYNC_H_
