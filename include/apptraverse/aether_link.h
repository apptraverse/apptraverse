#ifndef APPTRAVERSE_AETHER_LINK_H_
#define APPTRAVERSE_AETHER_LINK_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "aether-miscpp/types/result.h"
#include "aether/ae_context.h"
#include "aether/client.h"
#include "aether/remote_presence.h"
#include "apptraverse/byte_link.h"

namespace ae {
class HierarchicalStream;
}

namespace apptraverse {

struct AetherLinkOptions {
  // Use the SDK's cloud route for default peer message streams.
  bool cloud_relay_only{false};
  // Selected WORKs may have different receive windows. Use redundant relay
  // delivery only for applications with durable, deduplicated packets.
  bool redundant_relay_delivery{false};
  // Optional binary service endpoint; bypasses SharedNode fragmentation. TCP only.
  std::string raw_service_uid;
  // Disabled by default: send without availability observations and let the
  // durable SharedSync ACK/retry loop establish delivery.
  bool use_presence{false};
  bool explicit_presence_watches{false};
  // Optional availability gate for legacy callers. SharedNode uses observation
  // independently of its durable delivery and retry path.
  bool gate_delivery_on_presence{true};
  std::uint64_t presence_query_interval_us{1000000};
  std::uint64_t presence_result_ttl_us{5000000};
  std::uint64_t presence_query_timeout_us{5000000};
  std::uint64_t recreate_interval_us{5000000};
  // Direct P2pStream carries bounded, independent message fragments.
  // SharedSync supplies native serialization and durable ACK/retry.
  std::size_t max_message_bytes{1024 * 1024};
  // Adapter-thread notification for changed local/remote availability.
  std::function<void()> on_presence_changed;
#if AE_ENABLE_STREAM_HIERARCHY
  // Require an application-supplied stream for each SharedNode destination.
  // The separately configured raw binary service still uses its default port.
  bool require_attached_streams{false};
#endif
  // Optional model-thread admission policy for canonical peer UIDs. Run it
  // before allocating link state or accepting a default SDK message port.
  std::function<bool(std::string const&)> allow_peer;
};

struct AetherPeerObservation {
  LinkAvailability availability{LinkAvailability::Unknown};
  std::uint64_t observed_monotonic_us{};
};

bool HasDirectPresence(ae::OnlineType types);
AetherPeerObservation ObserveDirectPresence(ae::PeerPresence const& presence,
                                            bool cloud_online,
                                            std::uint64_t now_us);

// Cache of the native Client::QueryPeerPresence result. Expiry is Unknown.
// Query start time bounds freshness even if the native result arrives late.
class AetherPresenceSnapshot {
 public:
  void Observe(ae::Result<ae::PeerPresence, int> const& result,
               std::uint64_t query_started_us);
  void Forget();
  std::uint64_t QueryStarted() const { return query_started_us_.value_or(0); }
  LinkAvailability Availability(bool locally_online, std::uint64_t now_us,
                                std::uint64_t ttl_us) const;
  AetherPeerObservation CloudObservation(bool cloud_online, std::uint64_t now_us,
                                         std::uint64_t ttl_us) const;

 private:
  ae::PeerPresenceState state_{ae::PeerPresenceState::kUnknown};
  ae::PeerPresenceState cloud_state_{ae::PeerPresenceState::kUnknown};
  std::optional<std::uint64_t> query_started_us_;
};

struct AetherLinkStatistics {
  std::uint64_t data_accepted{0};
  std::uint64_t data_received{0};
  std::uint64_t data_completed{0};
  std::uint64_t presence_queries{0};
  std::uint64_t presence_errors{0};
  std::uint64_t presence_timeouts{0};
  std::uint64_t presence_online_results{0};
  std::uint64_t presence_offline_results{0};
  std::uint64_t presence_unknown_results{0};
  int last_presence_error{0};
  std::size_t presence_cloud_servers{0};
  std::size_t presence_queried_servers{0};
  std::size_t presence_timing_samples{0};
  std::uint64_t malformed_messages{0};
  std::uint64_t write_failures{0};
  std::uint64_t session_replacements{0};
  // Path flags are available for streams opened by the adapter.
  bool linked_tcp_endpoint{false};
  bool linked_udp_endpoint{false};
  std::size_t recommended_element_size{0};
  std::size_t maximum_element_size{0};
  bool writable{false};
};

// Model-thread adapter. The context, Client and its AetherApp must outlive it.
// Owns this Client's peer-port subscription and optionally subscribes to
// Client-owned presence requests for its watched peers.
// Multiple SharedNodes share this one byte link. Service uses one monotonic
// local timeline; it does not update AetherApp. With presence disabled, valid
// destinations report Unknown and sends need no Online result. The optional
// delivery gate requires native local Online and a fresh remote Online result.
// One business message per peer can be queued/in flight. Failure remains the
// SharedSyncRuntime's durable retry obligation, rather than a second SDK queue.
// An unwritable SDK stream retains that one frame for stall/recovery handling.
// No SafeStream or adaptive transport is layered on P2pStream. Reassembly is
// bounded and tolerates UDP loss/reordering; only complete messages are
// exposed.
class AetherByteLink final : public IByteLink {
 public:
  AetherByteLink(ae::AeContext const& context, ae::Client::ptr client,
                 AetherLinkOptions options = {});
  ~AetherByteLink() override;
  AetherByteLink(AetherByteLink const&) = delete;
  AetherByteLink& operator=(AetherByteLink const&) = delete;

#if AE_ENABLE_STREAM_HIERARCHY
  // Borrow a dedicated kMessages (Raw) stream from this Client's hierarchy.
  // Attach on both endpoints before sending. The application must detach
  // before destroying or reconfiguring its hierarchy. All calls use the
  // adapter's model thread. Attaching a replacement drops local fragment
  // state and SharedSync retains the message for retry.
  [[nodiscard]] bool AttachRawStream(ae::HierarchicalStream& stream);
  void DetachRawStream(ae::HierarchicalStream& stream);
#endif

  std::string const& EndpointId() const;
  bool WatchPeer(std::string const& endpoint);
  void SetPresenceWatch(std::string const& endpoint,bool enabled);
  void NetworkAvailable();
  void Service(std::uint64_t now_us);
  void SetReceiver(Receiver receiver) override;
  // A new byte stream must discard any incomplete frame from its predecessor.
  void SetRawServiceReceiver(Receiver receiver, std::function<void()> reset = {});
  void ConfigureRawService(std::string endpoint);
  bool ConfigureRawService(std::string endpoint, Receiver receiver,
                            std::function<void()> reset);
  bool Send(std::string const& destination,
            std::vector<std::uint8_t> const& bytes) override;
  LinkAvailability Availability(std::string const& destination) const override;
  LinkAvailability ObservedPresence(std::string const& destination) const;
  AetherPeerObservation ReadPresence(std::string const& destination) const;
  std::uint64_t PresenceQueryStarted(std::string const& destination) const;
  AetherLinkStatistics const& stats() const;
  AetherLinkStatistics PeerStats(std::string const& destination) const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace apptraverse

#endif  // APPTRAVERSE_AETHER_LINK_H_
