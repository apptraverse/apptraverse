#include "apptraverse/aether_connection.h"
#include <charconv>
#include <cstdlib>
#include <cstdarg>
#include "apptraverse/aether_telemetry.h"
#include "apptraverse/aether_telemetry_delivery.h"

#include <map>

#include "aether/ae_actions/select_client.h"
#include "aether/aether_app.h"
#include "aether/cloud_connections/cloud_server_connection.h"
#include "aether/cloud_connections/cloud_subscription.h"
#include "aether/work_cloud_api/client_api/client_api_safe.h"
#include "aether/config.h"
#include "aether/crypto.h"
#include "aether/global_ids.h"
#include "aether/registration_cloud.h"
#include "aether-miscpp/format/format.h"
#if defined(APPTRAVERSE_SERVICE_GATEWAY)
#  include "aether/connection_manager/work_parent_check.h"
#  if !AE_WSS_ONLY || !AE_NATIVE_WEBSOCKET || !AE_SUPPORT_WEBSOCKET || AE_SUPPORT_TCP || AE_SUPPORT_UDP
#    error "Service gateways require WSS-only transport"
#  endif
#endif
#if AE_SUPPORT_P2P
#  include "aether/peer/peer_types.h"
#endif
#include "apptraverse/aether_link.h"
#include "apptraverse/directory_domain_storage.h"
#ifdef APPTRAVERSE_MAILBOX_SERVICE_UID
#include "apptraverse/offline_mailbox.h"
#endif
namespace apptraverse {
namespace {
#if AE_SUPPORT_P2P && AE_SUPPORT_HOLE_PUNCH
std::optional<ae::AddressPort> ParseRendezvousEndpoint(std::string_view value) {
  ae::IpV4Addr ip{};
  for (std::size_t i = 0; i < 4; ++i) {
    auto const end = value.find(i == 3 ? ':' : '.');
    if (end == std::string_view::npos || end == 0) return {};
    unsigned octet{};
    auto const parsed = std::from_chars(value.data(), value.data() + end, octet);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + end ||
        octet > 255) return {};
    ip.ipv4_value[i] = static_cast<std::uint8_t>(octet);
    value.remove_prefix(end + 1);
  }
  if (value.empty() || ip.ipv4_value[0] == 0 || ip.ipv4_value[0] >= 224) return {};
  unsigned port{};
  auto const parsed =
      std::from_chars(value.data(), value.data() + value.size(), port);
  if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() ||
      port == 0 || port > 65535) return {};
  return ae::AddressPort{ae::Address{ip}, static_cast<std::uint16_t>(port)};
}

std::optional<ae::RendezvousSettings> ReadRendezvous(ae::Uid const& self) {
  constexpr std::string_view test_service = "4bb28061-35e4-47dc-bfd7-1bbfae68b22b";
  auto const* setting = std::getenv("APPTRAVERSE_AETHER_RENDEZVOUS_UID");
  std::string_view value = setting ? std::string_view{setting} : test_service;
  std::optional<ae::AddressPort> endpoint;
  if (!setting) {
    if (auto const* legacy = std::getenv("APPTRAVERSE_AETHER_RENDEZVOUS")) {
      value = std::string_view{legacy};
      auto const separator = value.find('@');
      if (separator != std::string_view::npos) {
        endpoint = ParseRendezvousEndpoint(value.substr(separator + 1));
        if (!endpoint) return {};
        value = value.substr(0, separator);
      }
    }
  }
  constexpr std::size_t uid_size = 36;
  if (value.size() != uid_size) return {};
  for (std::size_t i = 0; i < uid_size; ++i) {
    auto const c = value[i];
    bool const dash = i == 8 || i == 13 || i == 18 || i == 23;
    if (dash ? c != '-'
             : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                 (c >= 'A' && c <= 'F'))) return {};
  }
  auto const uid = ae::Uid::FromString(ae::UidString{value});
  if (uid.empty() || uid == self) return {};
  return ae::RendezvousSettings{uid, endpoint.value_or(ae::AddressPort{})};
}
#endif
}  // namespace

class AetherConnection {
 public:
#if defined(APPTRAVERSE_SERVICE_GATEWAY)
  std::optional<ae::PreparedRegistration> preparation;
  std::unique_ptr<ae::WorkParentCheck> parent_check;
  ae::Subscription parent_result;
  bool enrolled{false};
  bool verified{false};
#endif
  std::filesystem::path profile;
  std::unique_ptr<ae::AetherApp> sdk;
  ae::Client::ptr client;
  ae::Subscription selection;
  std::function<void(bool)> service_completion;
  ae::Subscription service_write;
  std::unique_ptr<AetherByteLink> link;
  std::unique_ptr<AetherTelemetryDelivery> telemetry;
  std::string telemetry_keeper_uid;
  bool telemetry_owner{true};
  bool connect_client{false};
  AetherStreamRouting routing;
  std::string client_name;
  std::string registration_parent_uid;
  std::function<bool(std::string const&)> allow_peer;
  std::shared_ptr<std::atomic<bool>> network_requested;
  bool selected{false}, failed{false};
  NetworkObservation network;
  std::string endpoint;
  std::uint64_t started{0}, serviced{0};
#if defined(APPTRAVERSE_LOCAL_AETHER_IDENTITY)
  std::uint64_t next_window_{};
#endif
  struct Confirmation {
    std::uint64_t monotonic{0};
    std::int64_t utc{0};
  };
  std::map<std::string, Confirmation> confirmations;
  explicit AetherConnection(std::filesystem::path path, std::string name,
                            std::string recipient, bool owner, bool connect,
                            std::shared_ptr<std::atomic<bool>> requested, std::string registration_parent,
                            std::function<bool(std::string const&)> peer_policy,
                            AetherStreamRouting stream_routing, AetherLoopbackRegistration loopback)
      : profile{std::move(path)},
        telemetry_keeper_uid{
#if APPTRAVERSE_AETHER_TELEMETRY_UPLOAD
            std::move(recipient)
#endif
        },
        telemetry_owner{owner},
        routing{stream_routing},
        client_name{std::move(name)},
#if defined(APPTRAVERSE_SERVICE_GATEWAY)
        registration_parent_uid{std::move(registration_parent)},
#else
        registration_parent_uid{registration_parent.empty()
            ? "3ac93165-3d37-4970-87a6-fa4ee27744e4" : std::move(registration_parent)},
#endif
        allow_peer{std::move(peer_policy)},
        network_requested{requested
                              ? std::move(requested)
                              : std::make_shared<std::atomic<bool>>(connect)} {
#if !APPTRAVERSE_AETHER_TELEMETRY_UPLOAD
    (void)recipient;
#endif
#if defined(APPTRAVERSE_SERVICE_GATEWAY)
    if (connect || network_requested->load() || loopback.port || client_name.empty()) {
      failed = true;
      return;
    }
#endif
    if (registration_parent_uid.size() != 36) { failed = true; return; }
    for (std::size_t i = 0; i != registration_parent_uid.size(); ++i) {
      auto c = registration_parent_uid[i]; bool dash = i == 8 || i == 13 || i == 18 || i == 23;
      if (dash ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) { failed = true; return; }
    }
    if (registration_parent_uid == "00000000-0000-0000-0000-000000000000") { failed = true; return; }
    if (!RegisterAppTraverseTelemetry()) {
      failed = true;
      return;
    }
    sdk = ae::AetherApp::Construct(
        ae::AetherAppContext{[this]() -> std::unique_ptr<ae::IDomainStorage> {
#ifdef APPTRAVERSE_AETHER_TELEMETRY_DISK_BYTES
          return std::make_unique<DirectoryDomainStorage>(
              profile, DirectoryDomainStorage::ObjectBudget{
                           ae::GlobalId::kTeleStatistics,
                           APPTRAVERSE_AETHER_TELEMETRY_DISK_BYTES});
#else
          return std::make_unique<DirectoryDomainStorage>(profile);
#endif
        }}.TelemetryOwner(telemetry_owner));
    if (!sdk) {
      failed = true;
      return;
    }
    if (loopback.signing_key && !loopback.port) { failed = true; return; }
    if (loopback.port) {
#if AE_SUPPORT_REGISTRATION
      auto cloud = sdk->aether()->registration_cloud.Load();
      if (!cloud) { failed = true; return; }
      // The persisted bootstrap cloud has a single registration server.
      // Change its endpoints before selection, when no route is active.
      auto& servers = cloud->servers();
      auto bootstrap = servers.find(ae::ServerId{0});
      if (servers.size() != 1 || bootstrap == servers.end()) { failed = true; return; }
      auto server = bootstrap->second.server.Load();
      if (!server) { failed = true; return; }
      ae::Endpoint endpoint{
          {ae::Address{ae::IpV4Addr{{127, 0, 0, 1}}}, loopback.port},
          ae::Protocol::kTcp};
      auto& endpoints = server->endpoints;
      if (endpoints.size() != 1 || endpoints.front().address != endpoint.address ||
          endpoints.front().port != endpoint.port || endpoints.front().protocol != endpoint.protocol) {
        endpoints = {endpoint};
        server->Register();
      }
      if (loopback.signing_key) {
#if AE_SIGNATURE == AE_HYDRO_SIGNATURE
        using PublicKey = ae::HydrogenSignPublicKey;
#elif AE_SIGNATURE == AE_ED25519
        using PublicKey = ae::SodiumSignPublicKey;
#endif
#if AE_SIGNATURE == AE_HYDRO_SIGNATURE || AE_SIGNATURE == AE_ED25519
        auto crypto = sdk->aether()->crypto.Load();
        if (!crypto) { failed = true; return; }
        crypto->signs_pk_[ae::kDefaultSignatureMethod] = PublicKey{*loopback.signing_key};
#else
        failed = true;
        return;
#endif
      }
#else
      failed = true;
      return;
#endif
    }
    if (telemetry_owner)
      telemetry = std::make_unique<AetherTelemetryDelivery>(
          ae::AeContext{*sdk}, ae::Client::ptr{}, telemetry_keeper_uid);
    StartSelection();
  }
  void StartSelection() {
#if defined(APPTRAVERSE_SERVICE_GATEWAY)
    // RegisterClient(prepared) already created the one permitted action.
    if (!enrolled) return;
#endif
    if (connect_client || !network_requested->load()) return;
    connect_client = true;
    started = serviced;
    selection =
        sdk->aether()
            ->SelectClient(
                ae::Uid::FromString(ae::UidString{registration_parent_uid}),
                client_name)
            .result_event()
            .Subscribe([this](auto const& result) {
              selected = true;
              failed = !result;
              if (result) client = result.value();
            });
  }
  ~AetherConnection() {
#if defined(APPTRAVERSE_SERVICE_GATEWAY)
    parent_result.Reset();
    parent_check.reset();
    preparation.reset();
#endif
    telemetry.reset();
    link.reset();
    selection.Reset();
    service_write.Reset();
    client = {};
    sdk.reset();
  }
  void Service(ConnectionTime time) {
    if (serviced == time.monotonic_us) return;
    if (failed) {
      if (telemetry) (void)telemetry->Tick();
      return;
    }
    serviced = time.monotonic_us;
    if (!started) started = serviced;
#if !defined(APPTRAVERSE_SERVICE_GATEWAY)
    StartSelection();
#endif
    sdk->Update(ae::Now());
    if (telemetry) (void)telemetry->Tick();
    if (!connect_client) return;
    if (sdk->IsExited() || (!selected && serviced - started > 120000000ULL)) {
      failed = true;
      return;
    }
#if defined(APPTRAVERSE_SERVICE_GATEWAY)
    if (failed || !verified) {
      if (enrolled && client.is_valid() && !failed) {
        sdk->aether().Save();
        enrolled = false;
      }
      return;
    }
#endif
    if (client.is_valid() && !link) {
#if AE_SUPPORT_P2P
      ae::PeerSettings peer_settings;
      peer_settings.app_id =
          ae::Uid::FromString("3ac93165-3d37-4970-87a6-fa4ee27744e4");
#if AE_SUPPORT_HOLE_PUNCH
      peer_settings.rendezvous = ReadRendezvous(client->uid());
#endif
      client->ConfigurePeer(std::move(peer_settings));
#endif
      client->connectivity_policy()
          .Load()
          ->ConfigureRxTimings()
          .ForAllPriorities(
              ae::RxTimingConf::Every(std::chrono::milliseconds{1000}));
      sdk->aether().Save();
      AetherLinkOptions options;
      options.cloud_relay_only = routing == AetherStreamRouting::CloudRelay;
#if defined(APPTRAVERSE_LOCAL_AETHER_IDENTITY)
      options.redundant_relay_delivery = options.cloud_relay_only;
#endif
      // Only explicitly watched peers are sampled. The transport may be
      // opened before its presence provider is attached.
      options.use_presence = true;
      options.explicit_presence_watches = true;
      options.gate_delivery_on_presence = false;
      // The native service message API also checks the connection's peer policy.
      options.allow_peer = allow_peer;
#ifdef APPTRAVERSE_MAILBOX_SERVICE_UID
      if (options.allow_peer) {
        auto peer_policy = std::move(options.allow_peer);
        options.allow_peer = [peer_policy = std::move(peer_policy)](std::string const& peer) {
          return peer == APPTRAVERSE_MAILBOX_SERVICE_UID || peer_policy(peer);
        };
      }
#endif
      link = std::make_unique<AetherByteLink>(*sdk->aether(), client, options);
      endpoint = link->EndpointId();
      if (telemetry_owner)
        telemetry = std::make_unique<AetherTelemetryDelivery>(
            ae::AeContext{*sdk}, client, telemetry_keeper_uid);
    }
    if (link) link->Service(serviced);
#if defined(APPTRAVERSE_LOCAL_AETHER_IDENTITY)
    // A reply can arrive on any selected WORK, including one that has not
    // acknowledged a ping yet. Keep the receive promise open on each relay.
    if (Phase() != TransportPhase::Connected) {
      next_window_ = 0;
    } else if (time.monotonic_us >= next_window_) {
      client->cloud_connection().CallApi(ae::ApiCall{[](auto& api, auto*) {
        api->SetReceiveWindow(0, 60000);
      }}, ae::RequestPolicy::All{});
      next_window_ = time.monotonic_us + 10000000;
    }
#endif
    if (telemetry) (void)telemetry->Tick();
  }
  TransportPhase Phase() const {
    if (failed) return TransportPhase::Failed;
    if (!connect_client) return TransportPhase::Stopped;
    if (!link) return TransportPhase::Starting;
    auto const presence = client->GetPresence();
    auto const usable_cloud = presence.aether_online &&
        network.network != Reachability::Unavailable &&
        network.internet != Reachability::Unavailable;
    return usable_cloud ||
               (routing == AetherStreamRouting::Automatic && HasDirectPresence(presence.online_types))
               ? TransportPhase::Connected
               : TransportPhase::Disconnected;
  }
  void NetworkChanged(NetworkObservation v) {
    if (v == network) return;
    bool restored = (v.network == Reachability::Available &&
                     network.network != v.network) ||
                    (v.internet == Reachability::Available &&
                     network.internet != v.internet);
    network = v;
    if (restored && link) link->NetworkAvailable();
  }
  PresenceReading Observe(PresenceTarget const& target, ConnectionTime time) {
    PresenceReading reading{};
    reading.value.target = target;
    reading.value.source = "aether.native";
    reading.value.valid_for_us = AetherLinkOptions{}.presence_result_ttl_us;
    if (target.scope != PresenceScope::Endpoint || !link || failed) return reading;

    auto const observation = link->ReadPresence(target.id);
    reading.observed_monotonic_us = observation.observed_monotonic_us;
    switch (observation.availability) {
      case LinkAvailability::Online:
        reading.value.state = PresenceState::Online;
        break;
      case LinkAvailability::Offline:
        reading.value.state = PresenceState::Offline;
        break;
      case LinkAvailability::Unknown:
        return reading;
    }
    auto const confirmed = observation.observed_monotonic_us;
    if (confirmed == 0 || confirmed > time.monotonic_us) return reading;

    auto& record = confirmations[target.id];
    if (confirmed != record.monotonic) {
      record.monotonic = confirmed;
      record.utc = time.utc_us -
                   static_cast<std::int64_t>(time.monotonic_us - confirmed);
    }
    reading.value.confirmed_utc_us = record.utc;
    return reading;
  }
};
namespace {
class Transport final : public IConnectionTransport {
  std::shared_ptr<AetherConnection> connection_;
  bool native_service_{};
  ae::Uid service_uid_{};
  std::string service_id_;
  Receiver service_receiver_;
  ae::CloudEventListener service_messages_;

 public:
  explicit Transport(std::shared_ptr<AetherConnection> c, bool native_service = false)
      : connection_{std::move(c)}, native_service_{native_service} {}
  void Service(ConnectionTime t) override { connection_->Service(t); }
  void NetworkChanged(NetworkObservation n) override {
    connection_->NetworkChanged(n);
  }
  bool Ready() const override { return connection_->link != nullptr; }
  TransportPhase Phase() const override { return connection_->Phase(); }
  std::string const& EndpointId() const override {
    return connection_->endpoint;
  }
  std::string Name() const override { return "aether"; }
  bool WatchPeer(std::string const& id) override {
    return Ready() && connection_->link->WatchPeer(id);
  }
  bool ConfigureRawService(std::string const& id, Receiver receiver,
                           std::function<void()> reset) override {
    if (!Ready()) return false;
    if (native_service_) {
      if (id.size() != 36 || !receiver) return false;
      auto uid = ae::Uid::FromString(ae::UidString{id});
      if (uid.empty() || uid == connection_->client->uid() || ae::Format("{}", uid) != id ||
          (connection_->allow_peer && !connection_->allow_peer(id))) return false;
      service_uid_ = uid;
      service_id_ = id;
      service_receiver_ = std::move(receiver);
      service_messages_ = ae::CloudEventListener{ae::ApiEventSubscriber{
          [this](ae::ClientApiSafe& api, auto*) {
            return api.send_message_event().Subscribe([this](ae::AeMessage const& message) {
              if (message.uid == service_uid_ && !message.data.empty() && message.data.size() <= 512)
                service_receiver_(service_id_, message.data);
            });
          }}, connection_->client->cloud_connection(), ae::RequestPolicy::All{}};
      return true;
    }
    return connection_->link->ConfigureRawService(id,std::move(receiver),std::move(reset));
  }
  void SetReceiver(Receiver r) override {
    if (Ready()) connection_->link->SetReceiver(std::move(r));
  }
  bool Send(std::string const& id,
            std::vector<std::uint8_t> const& data) override {
    if (native_service_ && id == service_id_) {
      if (connection_->Phase() != TransportPhase::Connected || data.empty() || data.size() > 512)
        return false;
      ae::AeMessage message{service_uid_, data};
      connection_->client->cloud_connection().CallApi(ae::ApiCall{[&](auto& api, auto*) {
        api->SendMessage(message);
      }});
      return true;
    }
    return Ready() && connection_->link->Send(id, data);
  }
  LinkAvailability Availability(std::string const&) const override {
    return LinkAvailability::Unknown;
  }
  Path PeerPath(std::string const& id) const override {
    auto s = connection_->link->PeerStats(id);
    return {s.linked_tcp_endpoint, s.linked_udp_endpoint};
  }
};
class Presence final : public IPresenceSource {
  std::shared_ptr<AetherConnection> connection_;
  std::vector<PresenceTarget> targets_;
  std::vector<PresenceReading> observations_;

 public:
  explicit Presence(std::shared_ptr<AetherConnection> c)
      : connection_{std::move(c)} {}
  ~Presence() override {
    if (connection_->link) {
      for (auto const& target : targets_) {
        if (target.scope == PresenceScope::Endpoint)
          connection_->link->SetPresenceWatch(target.id, false);
      }
    }
  }
  void Watch(PresenceTarget t) override {
    if (std::find(targets_.begin(), targets_.end(), t) == targets_.end())
      targets_.push_back(std::move(t));
  }
  void Unwatch(PresenceTarget const& target) override {
    std::erase(targets_, target);
    if (connection_->link && target.scope == PresenceScope::Endpoint)
      connection_->link->SetPresenceWatch(target.id, false);
  }
  void Service(ConnectionTime time) override {
    connection_->Service(time);
    observations_.clear();
    for (auto const& target : targets_) {
      if (connection_->link && target.scope == PresenceScope::Endpoint)
        connection_->link->SetPresenceWatch(target.id, true);
      observations_.push_back(connection_->Observe(target, time));
    }
  }
  void NetworkChanged(NetworkObservation n) override {
    connection_->NetworkChanged(n);
  }
  std::vector<PresenceReading> Observations() const override {
    return observations_;
  }
};
#ifdef APPTRAVERSE_MAILBOX_SERVICE_UID
// Infrastructure composition only: ChatSession and its application stay unaware
// of mailbox commands. The service itself explicitly selects the direct link.
class MailboxTransport final : public IConnectionTransport {
  std::unique_ptr<IConnectionTransport> direct_;
  std::unique_ptr<mailbox::OfflineMailboxLink> mailbox_;
  Receiver receiver_;
  std::string raw_service_;
 public:
  explicit MailboxTransport(std::unique_ptr<IConnectionTransport> direct)
      : direct_{std::move(direct)} {}
  void Service(ConnectionTime t) override {
    direct_->Service(t);
    if (direct_->Ready() && !mailbox_) {
      mailbox_ = std::make_unique<mailbox::OfflineMailboxLink>(
          *direct_, direct_->EndpointId(), APPTRAVERSE_MAILBOX_SERVICE_UID,
          APPTRAVERSE_MAILBOX_TTL_SECONDS * 1000ULL);
      mailbox_->SetRawServiceEndpoint(raw_service_);
      mailbox_->SetReceiver(receiver_);
    }
    if (mailbox_) mailbox_->Service(t.monotonic_us, t.utc_us);
  }
  void NetworkChanged(NetworkObservation n) override { direct_->NetworkChanged(n); }
  bool Ready() const override { return direct_->Ready() && mailbox_ != nullptr; }
  TransportPhase Phase() const override { return direct_->Phase(); }
  std::string const& EndpointId() const override { return direct_->EndpointId(); }
  std::string Name() const override { return direct_->Name(); }
  bool WatchPeer(std::string const& id) override { return direct_->WatchPeer(id); }
  bool ConfigureRawService(std::string const& id, Receiver receiver,
                           std::function<void()> reset) override {
    if (id == APPTRAVERSE_MAILBOX_SERVICE_UID ||
        !direct_->ConfigureRawService(id, std::move(receiver), std::move(reset))) return false;
    raw_service_ = id;
    if (mailbox_) mailbox_->SetRawServiceEndpoint(id);
    return true;
  }
  Path PeerPath(std::string const& id) const override { return direct_->PeerPath(id); }
  void SetReceiver(Receiver r) override {
    receiver_ = std::move(r);
    if (mailbox_) mailbox_->SetReceiver(receiver_);
  }
  bool Send(std::string const& id, std::vector<std::uint8_t> const& bytes) override {
    return mailbox_ && mailbox_->Send(id, bytes);
  }
  bool SendIdentified(std::string const& id, std::string const& identity,
                      std::vector<std::uint8_t> const& bytes) override {
    return mailbox_ && mailbox_->SendIdentified(id, identity, bytes);
  }
  void ForgetIdentified(std::string const& id, std::string const& identity) override {
    if (mailbox_) mailbox_->ForgetIdentified(id, identity);
  }
  bool SendTransient(std::string const& id, std::vector<std::uint8_t> const& bytes) override {
    return mailbox_ && mailbox_->SendTransient(id, bytes);
  }
  LinkAvailability Availability(std::string const&) const override {
    // A presence reading must not gate store-and-forward admission.
    return LinkAvailability::Unknown;
  }
};
#endif
}  // namespace
std::shared_ptr<AetherConnection> OpenAetherConnection(
    std::filesystem::path profile, std::string name,
    std::string telemetry_keeper_uid, bool telemetry_owner, bool connect_client,
    std::shared_ptr<std::atomic<bool>> network_requested, std::string registration_parent_uid,
    std::function<bool(std::string const&)> allow_peer, AetherStreamRouting routing,
    AetherLoopbackRegistration loopback) {
  return std::make_shared<AetherConnection>(
      std::move(profile), std::move(name), std::move(telemetry_keeper_uid),
      telemetry_owner, connect_client, std::move(network_requested),
      std::move(registration_parent_uid), std::move(allow_peer), routing,
      loopback);
}
#if defined(APPTRAVERSE_LOCAL_AETHER_IDENTITY)
std::shared_ptr<AetherConnection> OpenExistingAetherConnection(
    std::filesystem::path profile, std::string_view expected_uid, AetherStreamRouting routing) {
  if (expected_uid.size() != 36) return {};
  auto uid = ae::Uid::FromString(ae::UidString{expected_uid});
  if (uid.empty() || ae::Format("{}", uid) != expected_uid) return {};
  auto connection = OpenAetherConnection(std::move(profile), {}, {}, false, false, {}, {}, {}, routing);
  if (connection->failed) return {};
  connection->client = connection->sdk->aether()->SelectExistingClient(uid);
  if (!connection->client) return {};
  connection->selected = connection->connect_client = true;
  return connection;
}
#endif
std::unique_ptr<IConnectionTransport> MakeAetherTransport(
    std::shared_ptr<AetherConnection> c) {
#ifdef APPTRAVERSE_MAILBOX_SERVICE_UID
  return std::make_unique<MailboxTransport>(MakeDirectAetherTransport(std::move(c)));
#else
  return MakeDirectAetherTransport(std::move(c));
#endif
}
#if defined(APPTRAVERSE_SERVICE_GATEWAY)
std::optional<std::string> PrepareAetherRegistration(AetherConnection& c) {
  if (c.failed || c.connect_client || c.preparation) return std::nullopt;
  auto parent = ae::Uid::FromString(ae::UidString{c.registration_parent_uid});
  auto prepared = c.sdk->aether()->PrepareRegistration(c.client_name, parent);
  if (!prepared) return std::nullopt;
  auto fingerprint = prepared.Fingerprint();
  if (fingerprint.size() != 64) return std::nullopt;
  c.preparation.emplace(std::move(prepared));
  return fingerprint;
}

void CancelAetherRegistration(AetherConnection& c) {
  c.preparation.reset();
}

bool CommitAetherRegistration(AetherConnection& c, std::chrono::system_clock::time_point expiry) {
  if (!c.preparation) return false;
  auto prepared = std::move(*c.preparation);
  c.preparation.reset();
  if (c.failed || c.connect_client || !prepared.SetExpiration(expiry) ||
      !c.sdk->aether()->RegisterClient(std::move(prepared))) {
    c.failed = true;
    return false;
  }
  c.enrolled = true;
  c.network_requested->store(true);
  c.StartSelection();
  return c.connect_client;
}

std::optional<std::string> AetherRegistrationUid(AetherConnection const& c) {
  if (c.failed || c.enrolled || !c.selected || !c.client || c.parent_check) return std::nullopt;
  return ae::Format("{}", c.client->uid());
}

bool SelectExistingAetherClient(AetherConnection& c, std::string_view expected_uid) {
  if (c.failed || c.connect_client || c.preparation) return false;
  c.failed = true;
  if (expected_uid.size() != 36) return false;
  auto uid = ae::Uid::FromString(ae::UidString{expected_uid});
  if (uid.empty() || ae::Format("{}", uid) != expected_uid) return false;
  auto parent = ae::Uid::FromString(ae::UidString{c.registration_parent_uid});
  c.client = c.sdk->aether()->SelectExistingClient(c.client_name, uid, parent);
  if (!c.client) return false;
  c.connect_client = true;
  c.failed = false;
  return true;
}

bool CheckAetherWorkParents(AetherConnection& c, AetherWorkMap const& works,
                            std::function<void(bool)> completion) {
  if (c.failed || !c.client || c.selected || c.parent_check || !completion ||
      works.size() != 3) return false;
  std::map<ae::ServerId, ae::Endpoint> trusted;
  for (auto id : {20, 21, 24}) {
    auto entry = works.find(id);
    if (entry == works.end()) return false;
    std::string_view uri = entry->second;
    if (!uri.starts_with("wss://") || !uri.ends_with(":9023") || uri.size() <= 11) return false;
    auto host = uri.substr(6, uri.size() - 11);
    if (host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") != host.npos) return false;
    trusted.emplace(id, ae::Endpoint{{ae::NamedAddr{std::string{host}}, 9023},
                                     ae::Protocol::kWebSocketSecure});
  }
  auto parent = ae::Uid::FromString(ae::UidString{c.registration_parent_uid});
  c.parent_check = std::make_unique<ae::WorkParentCheck>(
      ae::AeContext{*c.sdk}, c.client, c.client->uid(), parent, trusted, std::chrono::seconds{60});
  c.parent_result = c.parent_check->result_event().Subscribe(
      [&c, done = std::move(completion)](bool accepted) {
        c.selected = true;
        c.verified = accepted;
        c.failed = !accepted;
        done(accepted);
      });
  return true;
}
#endif
std::unique_ptr<IConnectionTransport> MakeDirectAetherTransport(
    std::shared_ptr<AetherConnection> c) {
  return std::make_unique<Transport>(std::move(c));
}
std::unique_ptr<IConnectionTransport> MakeAetherServiceTransport(
    std::shared_ptr<AetherConnection> c) {
  return std::make_unique<Transport>(std::move(c), true);
}
ae::Client* NativeAetherClient(AetherConnection& connection) {
  if (!connection.client || !connection.link) return nullptr;
  return &*connection.client;
}
bool SendAetherServiceMessage(AetherConnection& connection, std::string_view destination,
                              std::string_view payload, std::function<void(bool)> completion) {
  if (connection.Phase() != TransportPhase::Connected || destination.size() != 36 ||
      payload.empty() || payload.size() > 512 || !completion || connection.service_completion)
    return false;
  const auto uid = ae::Uid::FromString(ae::UidString{destination});
  if (uid.empty() || uid == connection.client->uid()) return false;
  if (connection.allow_peer && !connection.allow_peer(std::string{destination})) return false;
  const ae::AeMessage message{uid, {payload.begin(), payload.end()}};
  ae::RequestPolicy::Variant policy = ae::RequestPolicy::MainServer{};
#if defined(APPTRAVERSE_LOCAL_AETHER_IDENTITY)
  // Local service commands are idempotent and may arrive on any WORK.
  if (connection.routing == AetherStreamRouting::CloudRelay)
    policy = ae::RequestPolicy::All{};
#endif
  auto& write = connection.client->cloud_connection().CallApi(
      ae::ApiCall{[&](ae::ApiContext<ae::AuthorizedApi>& api, auto*) {
        api->SendMessage(message);
      }}, policy);
  connection.service_completion = std::move(completion);
  connection.service_write = write.status_event().Subscribe(
      [&connection](ae::WriteAction::Status status) {
        auto done = std::move(connection.service_completion);
        if (done) done(status == ae::WriteAction::Status::kSuccess);
      });
  return true;
}
std::unique_ptr<IPresenceSource> MakeAetherPresence(
    std::shared_ptr<AetherConnection> c) {
  return std::make_unique<Presence>(std::move(c));
}
ConnectionAdapters MakeAetherConnectionAdapters(
    std::filesystem::path profile, std::string name,
    std::string telemetry_keeper_uid, bool telemetry_owner, bool connect_client,
    std::shared_ptr<std::atomic<bool>> network_requested, std::string registration_parent_uid,
    AetherStreamRouting routing) {
  auto c = OpenAetherConnection(
      std::move(profile), std::move(name), std::move(telemetry_keeper_uid),
      telemetry_owner, connect_client, std::move(network_requested), std::move(registration_parent_uid),
      {}, routing);
  return {MakeAetherTransport(c), MakeAetherPresence(c)};
}
}  // namespace apptraverse
