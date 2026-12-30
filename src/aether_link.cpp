#include <cstdarg>
#include "apptraverse/aether_link.h"
#include "apptraverse/raw_service_router.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <deque>
#include <limits>
#include <map>
#include <utility>

#include "aether-miscpp/format/format.h"
#include "aether/client_messages/p2p_message_stream.h"
#include "aether/client_messages/p2p_stream_write_budget.h"
#include "aether/connection_manager/peer_presence_query.h"
#include "aether/cloud_connections/cloud_server_connections.h"
#include "aether/cloud_connections/cloud_server_connection.h"
#include "aether/work_cloud_api/work_server_api/authorized_api.h"
#if AE_ENABLE_STREAM_HIERARCHY
#  include "aether/streams/stream_hierarchy.h"
#endif
#include "apptraverse/p2p_message_fragments.h"

namespace apptraverse {
namespace {

constexpr std::size_t kMaxPayload = 1024 * 1024;

std::uint64_t AddSaturated(std::uint64_t a, std::uint64_t b) {
  return b > std::numeric_limits<std::uint64_t>::max() - a
             ? std::numeric_limits<std::uint64_t>::max()
             : a + b;
}

bool ParseUid(std::string const& text, ae::Uid& uid) {
  if (text.size() != 36) {
    return false;
  }
  for (std::size_t i = 0; i < text.size(); ++i) {
    char const c = text[i];
    bool const dash = i == 8 || i == 13 || i == 18 || i == 23;
    if (dash ? c != '-'
             : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                 (c >= 'A' && c <= 'F'))) {
      return false;
    }
  }
  uid = ae::Uid::FromString(ae::UidString{std::string_view{text}});
  return !uid.empty();
}

std::string UidText(ae::Uid const& uid) { return ae::Format("{}", uid); }

LinkAvailability ToAvailability(ae::PeerPresenceState state) {
  switch (state) {
    case ae::PeerPresenceState::kOnline:
      return LinkAvailability::Online;
    case ae::PeerPresenceState::kOffline:
      return LinkAvailability::Offline;
    case ae::PeerPresenceState::kUnknown:
      return LinkAvailability::Unknown;
  }
  return LinkAvailability::Unknown;
}

}  // namespace

bool HasDirectPresence(ae::OnlineType types) {
  auto const direct_types = ae::OnlineType::kLan | ae::OnlineType::kDirectIp |
                            ae::OnlineType::kHolePunching;
  return ae::HasOnlineType(types, direct_types);
}

AetherPeerObservation ObserveDirectPresence(ae::PeerPresence const& presence,
                                            bool cloud_online,
                                            std::uint64_t now_us) {
  if (HasDirectPresence(presence.online_types)) {
    return {LinkAvailability::Online, now_us};
  }
  // The SDK exposes an expired, previously confirmed direct path as Offline
  // without a server observation. Loss of the local cloud alone is Unknown.
  if (!cloud_online &&
      presence.aether_state == ae::PeerPresenceState::kUnknown &&
      presence.state == ae::PeerPresenceState::kOffline) {
    return {LinkAvailability::Offline, now_us};
  }
  return {};
}

void AetherPresenceSnapshot::Observe(
    ae::Result<ae::PeerPresence, int> const& result,
    std::uint64_t query_started_us) {
  if (!result) {
    Forget();
    return;
  }
  state_ = result.value().state;
  cloud_state_ = result.value().aether_state;
  query_started_us_ = query_started_us;
}

void AetherPresenceSnapshot::Forget() {
  state_ = ae::PeerPresenceState::kUnknown;
  cloud_state_ = ae::PeerPresenceState::kUnknown;
  query_started_us_.reset();
}

LinkAvailability AetherPresenceSnapshot::Availability(
    bool locally_online, std::uint64_t now_us, std::uint64_t ttl_us) const {
  if (!locally_online) {
    return LinkAvailability::Offline;
  }
  if (!query_started_us_ || now_us < *query_started_us_ ||
      now_us - *query_started_us_ > ttl_us) {
    return LinkAvailability::Unknown;
  }
  return ToAvailability(state_);
}

AetherPeerObservation AetherPresenceSnapshot::CloudObservation(
    bool cloud_online, std::uint64_t now_us, std::uint64_t ttl_us) const {
  if (!cloud_online || !query_started_us_ || now_us < *query_started_us_ ||
      now_us - *query_started_us_ >= ttl_us ||
      cloud_state_ == ae::PeerPresenceState::kUnknown) {
    return {};
  }
  return {ToAvailability(cloud_state_), *query_started_us_};
}

struct AetherByteLink::Impl {
  struct Job {
    P2pMessageWriter framed;
    std::vector<std::uint8_t> raw;
    std::size_t offset{}, count{};
    bool plain;
    Job(std::vector<std::uint8_t> const& b, bool p):framed{b},raw{p?b:std::vector<std::uint8_t>{}},plain{p}{}
    auto Next(std::size_t budget) {
      if(!plain)return framed.Next(budget);
      count=std::min(budget,raw.size()-offset);
      return std::vector<std::uint8_t>{raw.begin()+offset,raw.begin()+offset+count};
    }
    void Advance(){if(plain)offset+=count;else framed.Advance();}
    bool done()const{return plain?offset==raw.size():framed.done();}
  };
  struct Peer {
    Peer(ae::Uid value, std::size_t max_message_bytes)
        : uid{value},
          packets{P2pMessageReader::Limits{.max_message_bytes =
                                               max_message_bytes}} {}
    ae::Uid uid;
    AetherPresenceSnapshot presence;
    AetherPeerObservation direct_presence;
    bool presence_watched{false};
    std::uint64_t next_query_us{0};
    std::uint64_t next_direct_sample_us{0};
    bool clock_started{false};
    std::uint64_t generation{0};
    std::uint64_t session_started_us{0};
    std::uint64_t last_write_progress_us{0};
    bool reset_needed{false};
    std::unique_ptr<ae::P2pStream> raw;
    ae::ByteIStream* attached{nullptr};
    P2pMessageReader packets;
    ae::Subscription chunk_sub;
    // Java MessageNode replies open an independent reverse port. Receiving a
    // reply must not replace the outgoing service stream (its remote reader
    // belongs to that original port).
    std::unique_ptr<ae::P2pStream> service_inbound;
    ae::Subscription service_inbound_sub;
    ae::Subscription write_sub;
    std::deque<Job> jobs;
    bool writing{false};
    std::optional<ae::WriteAction::Status> terminal;
    AetherLinkStatistics statistics;

    ae::ByteIStream* Stream() const {
      if (attached) {
        return attached;
      }
      return raw.get();
    }

    void Drop() {
      service_inbound_sub.Reset();
      service_inbound.reset();
      write_sub.Reset();
      chunk_sub.Reset();
      writing = false;
      terminal.reset();
      jobs.clear();
      attached = nullptr;
      raw.reset();
      packets.Reset();
    }
    ~Peer() { Drop(); }
  };

  Impl(ae::AeContext const& ctx, ae::Client::ptr value, AetherLinkOptions opts)
      : context{ctx}, client{std::move(value)}, options{opts} {
    assert(client.is_valid() && client.is_loaded());
    assert(
        (!options.use_presence || (options.presence_query_interval_us != 0 &&
                                   options.presence_result_ttl_us != 0 &&
                                   options.presence_query_timeout_us != 0)) &&
        options.recreate_interval_us != 0 && options.max_message_bytes != 0 &&
        options.max_message_bytes <= kMaxPayload);
    endpoint = UidText(client->uid());
    if (!options.raw_service_uid.empty()) raw_services.Configure(options.raw_service_uid, {});
    port_sub = client->message_stream_manager().new_port_event().Subscribe(
        [this](ae::P2pPortHandle& handle) {
          // This adapter owns the default message port. Leave hierarchical
          // streams and named services available to their own subscribers.
          if (stopped || !handle || handle.stream_id() != 0 ||
              handle.service() != ae::PeerService{} ||
              handle.destination() == client->uid()) {
            return;
          }
          if (!UsesDefaultPort(handle.destination())) {
            return;
          }
          auto* peer = Get(handle.destination());
          if (!peer || peer->attached) {
            return;
          }
          if (IsRawService(peer->uid) && peer->raw) {
            peer->service_inbound_sub.Reset();
            auto const service = UidText(peer->uid);
            raw_services.Reset(service);
            peer->service_inbound = std::make_unique<ae::P2pStream>(
                context, client.Load(), peer->uid, std::move(handle),
                ae::RequestPolicy::MainServer{}, RoutePolicy());
            peer->service_inbound_sub = peer->service_inbound->out_data_event().Subscribe(
                [this, service](ae::DataBuffer const& bytes) {
                  if (!stopped) raw_services.Receive(service, bytes);
                });
            return;
          }
          Bind(*peer, std::move(handle));
        });
  }
  ~Impl() {
    stopped = true;
    receiver = {};
    raw_services.Clear();
    query_sub.Reset();
    port_sub.Reset();
    peers.clear();
    client.Reset();
  }

  Peer* Get(ae::Uid const& uid) {
    auto const key = UidText(uid);
    if (!Allows(key)) return nullptr;
    auto found = peers.find(key);
    if (found == peers.end()) {
      auto peer = std::make_unique<Peer>(uid, options.max_message_bytes);
      peer->clock_started = serviced;
      found = peers.emplace(key, std::move(peer)).first;
    }
    return found->second.get();
  }
  bool Allows(std::string const& key) const {
    return !options.allow_peer || options.allow_peer(key);
  }
  bool IsRawService(ae::Uid const& uid) const {
    return raw_services.Contains(UidText(uid));
  }
  bool UsesDefaultPort([[maybe_unused]] ae::Uid const& uid) const {
#if AE_ENABLE_STREAM_HIERARCHY
    return !options.require_attached_streams || IsRawService(uid);
#else
    return true;
#endif
  }
  Peer* Watch(std::string const& text) {
    ae::Uid uid;
    if (!ParseUid(text, uid) || uid == client->uid()) {
      return nullptr;
    }
    auto* peer = Get(uid);
    if (peer && !peer->Stream() && UsesDefaultPort(uid)) {
      Bind(*peer, client->message_stream_manager().CreatePort(uid));
    }
    return peer;
  }
  LinkAvailability Availability(Peer const& peer) const {
    if (!options.use_presence) {
      return LinkAvailability::Unknown;
    }
    return peer.presence.Availability(client->IsLocallyOnline(), now_us,
                                      options.presence_result_ttl_us);
  }
  bool WatchesPresence(Peer const& peer) const {
    return options.use_presence &&
           (!options.explicit_presence_watches || peer.presence_watched);
  }
  void SampleDirectPresence(Peer& peer, bool cloud_online) {
    if (now_us < peer.next_direct_sample_us) {
      return;
    }
    peer.direct_presence = ObserveDirectPresence(
        client->GetPeerPresence(peer.uid), cloud_online, now_us);
    peer.next_direct_sample_us =
        AddSaturated(now_us, options.presence_query_interval_us);
  }
  AetherPeerObservation ReadPresence(Peer const& peer, bool cloud_online) const {
    auto const& direct = peer.direct_presence;
    auto const fresh_direct =
        now_us >= direct.observed_monotonic_us &&
        now_us - direct.observed_monotonic_us < options.presence_result_ttl_us;
    if (fresh_direct && direct.availability == LinkAvailability::Online) {
      return direct;
    }
    if (cloud_online) {
      return peer.presence.CloudObservation(true, now_us,
                                            options.presence_result_ttl_us);
    }
    return fresh_direct ? direct : AetherPeerObservation{};
  }
  void CapturePresenceDiagnostics() {
    auto& peer = query_peer->statistics;
    peer.presence_cloud_servers = query_action->peer_cloud_server_ids().size();
    peer.presence_queried_servers = query_action->queried_server_ids().size();
    auto const& samples = query_action->samples();
    peer.presence_timing_samples = static_cast<std::size_t>(
        std::count_if(samples.begin(), samples.end(),
                      [](auto const& sample) { return sample.has_timing; }));
    statistics.presence_cloud_servers = peer.presence_cloud_servers;
    statistics.presence_queried_servers = peer.presence_queried_servers;
    statistics.presence_timing_samples = peer.presence_timing_samples;
  }
  void QueryPresence() {
    if (query_peer != nullptr) {
      bool const timed_out =
          now_us >= query_started_us &&
          now_us - query_started_us >= options.presence_query_timeout_us;
      if (!query_done && !query_action->is_finished()) {
        if (!timed_out) {
          return;
        }
        if (!query_timed_out) {
          CapturePresenceDiagnostics();
          query_peer->presence.Forget();
          ++statistics.presence_timeouts;
          ++query_peer->statistics.presence_timeouts;
          query_timed_out = true;
        }
        // Keep the original start time until this action finishes or we
        // observe a different peer. The same unfinished query may be reused.
      } else {
        if (!query_done) {
          query_peer->presence.Forget();
          // The SDK has no result replay for synchronous completion.
          ++statistics.presence_errors;
          ++query_peer->statistics.presence_errors;
        }
        // Complete emits result_event before Finish. Replacing the Client-owned
        // action is safe here on the next Service call, outside that callback.
        query_sub.Reset();
        query_peer = nullptr;
        query_action = nullptr;
      }
    }
    auto const can_query = options.gate_delivery_on_presence
                               ? client->IsLocallyOnline()
                               : client->IsAetherOnline();
    if (peers.empty() || !can_query) {
      return;
    }
    auto next = peers.upper_bound(last_queried);
    if (next == peers.end()) {
      next = peers.begin();
    }
    for (std::size_t count = 0; count < peers.size(); ++count) {
      auto& peer = *next->second;
      if (WatchesPresence(peer) && &peer != query_peer &&
          now_us >= peer.next_query_us) {
        query_sub.Reset();
        last_queried = next->first;
        query_peer = &peer;
        query_started_us = now_us;
        query_done = false;
        query_timed_out = false;
        peer.next_query_us =
            AddSaturated(now_us, options.presence_query_interval_us);
        ++statistics.presence_queries;
        ++peer.statistics.presence_queries;
        // The Client owns the request; this adapter observes one at a time.
        query_action = &client->QueryPeerPresence(peer.uid);
        query_sub =
            query_action->result_event().Subscribe([this](auto const& result) {
              if (stopped || query_peer == nullptr) {
                return;
              }
              query_done = true;
              if (!WatchesPresence(*query_peer)) {
                return;
              }
              CapturePresenceDiagnostics();
              query_peer->presence.Observe(result, query_started_us);
              if (!result) {
                ++statistics.presence_errors;
                ++query_peer->statistics.presence_errors;
                statistics.last_presence_error = result.error();
                query_peer->statistics.last_presence_error = result.error();
              } else {
                switch (result.value().state) {
                  case ae::PeerPresenceState::kOnline:
                    ++statistics.presence_online_results;
                    ++query_peer->statistics.presence_online_results;
                    break;
                  case ae::PeerPresenceState::kOffline:
                    ++statistics.presence_offline_results;
                    ++query_peer->statistics.presence_offline_results;
                    break;
                  case ae::PeerPresenceState::kUnknown:
                    ++statistics.presence_unknown_results;
                    ++query_peer->statistics.presence_unknown_results;
                    break;
                }
              }
            });
        return;  // One observed query at a time, without catch-up requests.
      }
      if (++next == peers.end()) {
        next = peers.begin();
      }
    }
  }
  void BeginBinding(Peer& peer) {
    bool const replacement = peer.generation != 0;
    peer.Drop();
    if (replacement) {
      ++statistics.session_replacements;
      ++peer.statistics.session_replacements;
    }
    ++peer.generation;
    peer.session_started_us = now_us;
    peer.last_write_progress_us = now_us;
    peer.reset_needed = false;
  }
  ae::StreamRoutePolicy RoutePolicy() const {
    return options.cloud_relay_only
        ? ae::StreamRoutePolicy{.lan = false, .direct_ip = false, .cloud = true,
                                .keep_backup_channels = true, .hole_punching = false}
        : ae::StreamRoutePolicy{};
  }
  void Bind(Peer& peer, ae::P2pPortHandle handle) {
    BeginBinding(peer);
    if (IsRawService(peer.uid)) raw_services.Reset(UidText(peer.uid));
    ae::RequestPolicy::Variant policy = ae::RequestPolicy::MainServer{};
    if (options.cloud_relay_only && options.redundant_relay_delivery && !IsRawService(peer.uid))
      policy = ae::RequestPolicy::All{};
    peer.raw = std::make_unique<ae::P2pStream>(context, client.Load(), peer.uid,
                                               std::move(handle), policy, RoutePolicy());
    Subscribe(peer);
  }
  void Bind(Peer& peer, ae::ByteIStream& stream) {
    BeginBinding(peer);
    peer.attached = &stream;
    Subscribe(peer);
  }
  void Subscribe(Peer& peer) {
    auto* const raw_peer = &peer;
    auto const generation = peer.generation;
    peer.chunk_sub = peer.Stream()->out_data_event().Subscribe(
        [this, raw_peer, generation](ae::DataBuffer const& data) {
          if (!stopped && raw_peer->generation == generation) {
            if (!raw_peer->attached && IsRawService(raw_peer->uid)) {
              raw_services.Receive(UidText(raw_peer->uid), data);
              return;
            }
            auto const malformed_before = raw_peer->packets.malformed();
            auto message = raw_peer->packets.Receive(data, now_us);
            auto const malformed =
                raw_peer->packets.malformed() - malformed_before;
            statistics.malformed_messages += malformed;
            raw_peer->statistics.malformed_messages += malformed;
            if (message) Receive(*raw_peer, *message);
          }
        });
  }
  // For a single durable fragment, use the already connected WORKs. Waiting
  // for a new peer stream to resolve its destination cloud can take several
  // retry intervals. The receiver still uses the normal SDK delivery window
  // and SharedSync retains the packet until the application ACK arrives.
  bool SendRelayFragment(Peer& peer, std::vector<std::uint8_t> const& bytes) {
    if (!options.cloud_relay_only || !options.redundant_relay_delivery ||
        peer.attached || IsRawService(peer.uid) || !peer.jobs.empty() ||
        bytes.size() > 4096) return false;
    P2pMessageWriter writer{bytes};
    auto fragment = writer.Next(8192);
    if (fragment.empty()) return false;
    writer.Advance();
    if (!writer.done()) return false;
    auto& manager = client->message_stream_manager();
    ae::AeMessage frame{peer.uid, manager.Frame(0, std::move(fragment))};
    bool submitted = false;
    client->cloud_connection().ForServers([&](auto* server) {
      auto* connection = server->client_connection();
      if (!connection) return;
      auto const info = connection->stream_info();
      if (info.link_state != ae::LinkState::kLinked || !info.is_writable ||
          info.max_element_size < frame.data.size()) return;
      connection->AuthorizedApiCall(ae::SubApi<ae::AuthorizedApi>{
          [&](auto& api) { api->SendMessage(frame); }});
      submitted = true;
    }, ae::RequestPolicy::All{});
    if (submitted)
      manager.RecordSent(peer.uid, 0, ae::PeerRoute::kCloud, frame.data.size());
    return submitted;
  }
  bool Queue(Peer& peer, std::vector<std::uint8_t> const& bytes) {
    if (!peer.jobs.empty()) {
      return false;
    }
    peer.jobs.emplace_back(bytes, !peer.attached && IsRawService(peer.uid));
    // Start the stall window with this newly queued frame. Idle time since a
    // previous successful write is not evidence that the new frame is stalled.
    peer.last_write_progress_us = now_us;
    return true;
  }
  void Receive(Peer& peer, ae::DataBuffer const& data) {
    if (data.empty() || data.size() > options.max_message_bytes) {
      ++statistics.malformed_messages;
      ++peer.statistics.malformed_messages;
      return;
    }
    ++statistics.data_received;
    ++peer.statistics.data_received;
    if (receiver) {
      receiver(UidText(peer.uid), data);
    }
  }
  void Pump(Peer& peer) {
    if (peer.terminal) {
      auto const status = *peer.terminal;
      peer.write_sub.Reset();
      peer.terminal.reset();
      peer.writing = false;
      if (status != ae::WriteAction::Status::kSuccess) {
        ++statistics.write_failures;
        ++peer.statistics.write_failures;
        peer.reset_needed = true;
      } else if (!peer.jobs.empty()) {
        peer.last_write_progress_us = now_us;
        auto& job = peer.jobs.front();
        job.Advance();
        if (job.done()) {
          ++statistics.data_completed;
          ++peer.statistics.data_completed;
          peer.jobs.pop_front();
        }
      }
    }
    auto const availability = Availability(peer);
    auto const stalled =
        now_us >= peer.last_write_progress_us &&
        now_us - peer.last_write_progress_us >= options.recreate_interval_us;
    if ((peer.reset_needed ||
         ((!options.use_presence || !options.gate_delivery_on_presence ||
           availability == LinkAvailability::Offline) &&
          stalled && !peer.jobs.empty())) &&
        now_us >= peer.session_started_us &&
        now_us - peer.session_started_us >= options.recreate_interval_us) {
      // SharedNode retains the pending business message for durable retry.
      if (auto* attached = peer.attached) {
        // Recovery of the application stream belongs to its owner.
        Bind(peer, *attached);
      } else if (peer.raw) {
        Bind(peer, client->message_stream_manager().CreatePort(peer.uid));
      }
    }
    peer.packets.Expire(now_us);
    auto* stream = peer.Stream();
    if (peer.reset_needed || peer.writing || !stream ||
        (options.use_presence && options.gate_delivery_on_presence &&
         availability != LinkAvailability::Online)) {
      return;
    }
    auto const info = stream->stream_info();
    if (peer.jobs.empty() || !info.is_writable || info.max_element_size == 0) {
      return;
    }
    auto& job = peer.jobs.front();
    auto const budget = std::min<std::size_t>(
        65535,
        ae::P2pStreamWritePayloadLimitFromChannelMax(info.max_element_size));
    auto chunk = job.Next(budget);
    if (chunk.empty()) {
      peer.reset_needed = true;
      return;
    }
    peer.writing = true;
    auto const generation = peer.generation;
    auto* const raw_peer = &peer;
    auto& action = stream->Write(std::move(chunk));
    if (action.is_finished()) {
      // The SDK provides no readable status after synchronous completion.
      peer.terminal = ae::WriteAction::Status::kFail;
      return;
    }
    peer.write_sub = action.status_event().Subscribe(
        [this, raw_peer, generation](ae::WriteAction::Status status) {
          if (!stopped && raw_peer->generation == generation) {
            raw_peer->terminal = status;
          }
        });
  }

  ae::AeContext context;
  ae::Client::ptr client;
  AetherLinkOptions options;
  std::string endpoint;
  IByteLink::Receiver receiver;
  RawServiceRouter raw_services;
  std::map<std::string, std::unique_ptr<Peer>> peers;
  ae::Subscription port_sub;
  ae::Subscription query_sub;
  Peer* query_peer{nullptr};
  ae::PeerPresenceQuery* query_action{nullptr};
  std::string last_queried;
  std::uint64_t query_started_us{0};
  bool query_done{false};
  bool query_timed_out{false};
  AetherLinkStatistics statistics;
  std::uint64_t now_us{0};
  std::optional<bool> observed_local_online;
  std::map<std::string, LinkAvailability> observed_presence;
  bool serviced{false};
  bool stopped{false};
};

AetherByteLink::AetherByteLink(ae::AeContext const& context,
                               ae::Client::ptr client,
                               AetherLinkOptions options)
    : impl_{std::make_unique<Impl>(context, std::move(client), options)} {}
AetherByteLink::~AetherByteLink() = default;
#if AE_ENABLE_STREAM_HIERARCHY
bool AetherByteLink::AttachRawStream(ae::HierarchicalStream& stream) {
  auto const uid = stream.destination();
  if (stream.id() == 0 ||
      stream.definition().delivery != ae::StreamDelivery::kMessages ||
      uid.empty() || uid == impl_->client->uid() || impl_->IsRawService(uid)) {
    return false;
  }
  auto* peer = impl_->Get(uid);
  if (!peer) return false;
  if (peer->attached != &stream) {
    impl_->Bind(*peer, stream);
  }
  return true;
}
void AetherByteLink::DetachRawStream(ae::HierarchicalStream& stream) {
  auto const peer = impl_->peers.find(UidText(stream.destination()));
  if (peer != impl_->peers.end() && peer->second->attached == &stream) {
    peer->second->Drop();
  }
}
#endif
std::string const& AetherByteLink::EndpointId() const {
  return impl_->endpoint;
}
bool AetherByteLink::WatchPeer(std::string const& endpoint) {
  auto* peer = impl_->Watch(endpoint);
  return peer && peer->Stream();
}
void AetherByteLink::SetPresenceWatch(std::string const& endpoint, bool enabled) {
  if (enabled) {
    if (auto* peer = impl_->Watch(endpoint); peer && !peer->presence_watched) {
      peer->presence_watched = true;
      if (impl_->WatchesPresence(*peer)) {
        impl_->SampleDirectPresence(*peer, impl_->client->IsAetherOnline());
      }
    }
    return;
  }
  ae::Uid uid;
  if (!ParseUid(endpoint, uid)) {
    return;
  }
  auto const peer = impl_->peers.find(UidText(uid));
  if (peer != impl_->peers.end()) {
    peer->second->presence_watched = false;
    peer->second->presence.Forget();
    peer->second->direct_presence = {};
    peer->second->next_direct_sample_us = 0;
  }
}
void AetherByteLink::NetworkAvailable() {
  for (auto const& [key, peer] : impl_->peers) peer->presence.Forget();
  // A confirmation from the old route cannot establish online on the new one.
  auto& cloud = impl_->client->cloud_connection();
  auto policy = impl_->client->connectivity_policy().Load();
  for (auto* server : cloud.servers()) {
    if (auto* state = policy->FindServerPresence(server->server_id()))
      state->has_confirmed_schedule = false;
  }
  cloud.Restream();
}
void AetherByteLink::Service(std::uint64_t now_us) {
  assert(!impl_->serviced || now_us >= impl_->now_us);
  impl_->now_us = now_us;
  if (impl_->options.use_presence) {
    impl_->QueryPresence();
  }
  auto const cloud_online =
      impl_->options.use_presence && impl_->client->IsAetherOnline();
  for (auto const& [key, peer] : impl_->peers) {
    if (!peer->clock_started) {
      peer->clock_started = true;
      peer->session_started_us = now_us;
      peer->last_write_progress_us = now_us;
    }
    if (impl_->WatchesPresence(*peer)) {
      impl_->SampleDirectPresence(*peer, cloud_online);
    }
    impl_->Pump(*peer);
  }
  bool changed = !impl_->observed_local_online || *impl_->observed_local_online != impl_->client->IsLocallyOnline();
  impl_->observed_local_online = impl_->client->IsLocallyOnline();
  for (auto const& [key, peer] : impl_->peers) {
    auto const value = impl_->WatchesPresence(*peer)
        ? impl_->ReadPresence(*peer, cloud_online).availability
        : LinkAvailability::Unknown;
    auto [it, inserted] = impl_->observed_presence.emplace(key, value);
    if (inserted || it->second != value) {
      it->second = value;
      changed = true;
    }
  }
  impl_->serviced = true;
  if (changed && impl_->options.on_presence_changed) impl_->options.on_presence_changed();
}
void AetherByteLink::SetReceiver(Receiver receiver) {
  impl_->receiver = std::move(receiver);
}
void AetherByteLink::SetRawServiceReceiver(Receiver receiver, std::function<void()> reset) {
  impl_->raw_services.Configure(impl_->options.raw_service_uid,std::move(receiver),std::move(reset));
}
void AetherByteLink::ConfigureRawService(std::string endpoint) {
  ae::Uid parsed;
  if (ParseUid(endpoint, parsed)) endpoint = UidText(parsed);
  if (!impl_->Allows(endpoint)) return;
  impl_->options.raw_service_uid = endpoint;
  impl_->raw_services.Configure(std::move(endpoint),{});
}
bool AetherByteLink::ConfigureRawService(std::string endpoint, Receiver receiver,
                                        std::function<void()> reset) {
  ae::Uid parsed;
  if (!ParseUid(endpoint,parsed) || parsed==impl_->client->uid()) return false;
  endpoint = UidText(parsed);
  if (!impl_->Allows(endpoint)) return false;
  impl_->raw_services.Configure(endpoint,std::move(receiver),std::move(reset));
  return WatchPeer(endpoint);
}
bool AetherByteLink::Send(std::string const& destination,
                          std::vector<std::uint8_t> const& bytes) {
  if (bytes.empty() || bytes.size() > impl_->options.max_message_bytes) {
    return false;
  }
  auto* peer = impl_->Watch(destination);
  if (peer == nullptr || !peer->Stream() || peer->reset_needed ||
      (impl_->options.use_presence &&
       impl_->options.gate_delivery_on_presence &&
       impl_->Availability(*peer) != LinkAvailability::Online) ||
      (!impl_->SendRelayFragment(*peer, bytes) && !impl_->Queue(*peer, bytes))) {
    return false;
  }
  // Retain one frame even while the SDK is unwritable. Pump can then detect
  // a stalled queued write and recreate its session; refusing before Queue
  // leaves an empty, unwritable session outside that recovery path forever.
  ++impl_->statistics.data_accepted;
  ++peer->statistics.data_accepted;
  return true;
}
LinkAvailability AetherByteLink::Availability(
    std::string const& destination) const {
  ae::Uid uid;
  if (!ParseUid(destination, uid) || uid == impl_->client->uid()) {
    return LinkAvailability::Offline;
  }
  if (!impl_->options.use_presence || !impl_->options.gate_delivery_on_presence) {
    return LinkAvailability::Unknown;
  }
  if (!impl_->client->IsLocallyOnline()) {
    return LinkAvailability::Offline;
  }
  auto const found = impl_->peers.find(UidText(uid));
  return found == impl_->peers.end() ? LinkAvailability::Unknown
                                     : impl_->Availability(*found->second);
}
LinkAvailability AetherByteLink::ObservedPresence(
    std::string const& destination) const {
  return ReadPresence(destination).availability;
}
AetherPeerObservation AetherByteLink::ReadPresence(
    std::string const& destination) const {
  ae::Uid uid;
  if (!ParseUid(destination, uid) || uid == impl_->client->uid()) {
    return {LinkAvailability::Offline, impl_->now_us};
  }
  auto const found = impl_->peers.find(UidText(uid));
  if (found == impl_->peers.end() || !impl_->WatchesPresence(*found->second)) {
    return {};
  }
  return impl_->ReadPresence(*found->second, impl_->client->IsAetherOnline());
}
std::uint64_t AetherByteLink::PresenceQueryStarted(std::string const& destination) const {
  auto it=impl_->peers.find(destination);
  return it==impl_->peers.end()?0:it->second->presence.QueryStarted();
}
AetherLinkStatistics const& AetherByteLink::stats() const {
  return impl_->statistics;
}
AetherLinkStatistics AetherByteLink::PeerStats(
    std::string const& destination) const {
  ae::Uid uid;
  if (!ParseUid(destination, uid)) {
    return {};
  }
  auto const found = impl_->peers.find(UidText(uid));
  if (found == impl_->peers.end()) {
    return {};
  }
  auto statistics = found->second->statistics;
  if (found->second->raw) {
    auto const path = found->second->raw->InspectSendPathTransport();
    statistics.linked_tcp_endpoint = path.linked_tcp_endpoint;
    statistics.linked_udp_endpoint = path.linked_udp_endpoint;
    statistics.recommended_element_size = path.aggregated.rec_element_size;
    statistics.maximum_element_size = path.aggregated.max_element_size;
    statistics.writable = path.aggregated.is_writable;
  } else if (auto const* stream = found->second->attached) {
    auto const info = stream->stream_info();
    statistics.recommended_element_size = info.rec_element_size;
    statistics.maximum_element_size = info.max_element_size;
    statistics.writable = info.is_writable;
  }
  return statistics;
}

}  // namespace apptraverse
