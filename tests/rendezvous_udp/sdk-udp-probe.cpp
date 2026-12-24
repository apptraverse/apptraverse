// Copyright 2026 Aethernet Inc. Licensed under the Apache License, Version 2.0.
#include <algorithm>
#include <charconv>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "aether-miscpp/format/format.h"
#include "aether/ae_actions/select_client.h"
#include "aether/aether_app.h"
#include "aether/client_connectivity_policy.h"
#include "aether/client_messages/p2p_message_stream.h"
#include "aether/global_ids.h"
#include "aether/peer/rendezvous_service.h"
#include "aether/registration_cloud.h"
#include "aether/peer/peer_transport.h"
#include "aether/peer/rendezvous_client.h"
#include "aether/streams/stream_hierarchy.h"

#if !AE_SUPPORT_P2P || !AE_SUPPORT_HOLE_PUNCH
#error The rendezvous service requires the Æther rendezvous user config.
#endif

namespace {
std::optional<unsigned> Number(std::string_view value, unsigned limit) {
  unsigned number{};
  auto const result = std::from_chars(value.data(), value.data() + value.size(), number);
  if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
      number == 0 || number > limit) return {};
  return number;
}

std::optional<ae::Address> ParsePublicIpv4(std::string_view value) {
  ae::IpV4Addr ip{};
  for (std::size_t i = 0; i < 4; ++i) {
    auto const separator = value.find('.');
    if ((i != 3) != (separator != std::string_view::npos)) return {};
    auto const octet = value.substr(0, separator);
    unsigned number{};
    auto const result = std::from_chars(octet.data(), octet.data() + octet.size(), number);
    if (result.ec != std::errc{} || result.ptr != octet.data() + octet.size() ||
        number > 255) return {};
    ip.ipv4_value[i] = static_cast<std::uint8_t>(number);
    if (i != 3) value.remove_prefix(separator + 1);
  }
  if (ip.ipv4_value[0] == 0 || ip.ipv4_value[0] >= 224) return {};
  return ae::Address{ip};
}

std::optional<ae::SodiumSignPublicKey> ParseTrustKey(std::string_view hex) {
  ae::SodiumSignPublicKey key{};
  if (hex.size() != key.key.size() * 2) return {};
  for (auto& byte : key.key) {
    auto const parsed = std::from_chars(hex.data(), hex.data() + 2, byte, 16);
    if (parsed.ec != std::errc{} || parsed.ptr != hex.data() + 2) return {};
    hex.remove_prefix(2);
  }
  return key;
}

std::unique_ptr<ae::AetherApp> ConstructIsolated() {
  auto const* ip = std::getenv("APPTRAVERSE_RENDEZVOUS_REGISTRATION_IPV4");
  auto const* port = std::getenv("APPTRAVERSE_RENDEZVOUS_REGISTRATION_PORT");
  auto const* key = std::getenv("APPTRAVERSE_RENDEZVOUS_TRUST_PUBLIC_KEY");
  auto const address = ip ? ParsePublicIpv4(ip) : std::nullopt;
  auto const reg_port = Number(port ? port : "9010", 65535);
  auto const trust = key ? ParseTrustKey(key) : std::nullopt;
  if (!address || !reg_port || !trust) throw std::invalid_argument("Missing isolated registration settings");
  ae::AetherAppContext context;
  std::move(context).RegistrationCloudFactory([&](ae::AetherAppContext const& ctx)
                                                  -> ae::Cloud::ptr {
    auto cloud = ctx.aether()->registration_cloud;
    if (cloud.is_valid()) return ae::Cloud::ptr{cloud};
    auto isolated = ae::RegistrationCloud::ptr::Create(
        ae::CreateWith{ctx.domain()}.with_id(ae::GlobalId::kRegistrationCloud), ctx.aether());
    isolated->AddServerSettings(
        ae::Endpoint{{*address, static_cast<std::uint16_t>(*reg_port)}, ae::Protocol::kTcp});
    return ae::Cloud::ptr{isolated};
  }).CryptoFactory([&](ae::AetherAppContext const& ctx) {
    auto crypto = ctx.aether()->crypto;
    if (!crypto.is_valid()) {
      crypto = ae::Crypto::ptr::Create(
          ae::CreateWith{ctx.domain()}.with_id(ae::GlobalId::kCrypto));
    }
    crypto->signs_pk_[ae::SignatureMethod::kEd25519] = *trust;
    return crypto;
  });

  return ae::AetherApp::Construct(std::move(context));
}
}

#if AE_SUPPORT_P2P && AE_SUPPORT_HOLE_PUNCH && AE_ENABLE_STREAM_HIERARCHY
namespace ae::examples::peer_rendezvous {
volatile std::sig_atomic_t stopping{};
Uid ParseUid(char const* text) {
  if (!text) throw std::invalid_argument("Missing root UID");
  std::string_view value{text};
  if (value.size() != UidString::kUidStringSize) {
    throw std::invalid_argument("Invalid UID");
  }
  auto uid = Uid::FromString(UidString{value});
  if (uid.empty()) {
    throw std::invalid_argument("Empty UID");
  }
  return uid;
}
bool Wait(AetherApp& app, auto predicate, unsigned seconds) {
  auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds{seconds};
  while (!stopping && !predicate() &&
         std::chrono::steady_clock::now() < deadline) {
    auto wakeup = app.Update(Now());
    app.WaitUntil(std::min(wakeup, Now() + std::chrono::milliseconds{2}));
  }
  return predicate();
}
PeerService DemoService() {
  return {Uid::FromString("a89d9189-9e39-4a22-ae70-112812720102"), 1};
}
struct Echo {
  std::unique_ptr<P2pStream> stream;
  Subscription received;
};
int Run(int argc, char** argv) {
  std::signal(SIGINT, [](int) { stopping = 1; });
  std::signal(SIGTERM, [](int) { stopping = 1; });
  auto const root = ParseUid(std::getenv("APPTRAVERSE_RENDEZVOUS_ROOT_UID"));
  auto app = ConstructIsolated();
  Client::ptr client;
  bool failed = false;
  auto serve = std::string{argv[1]} == "serve";
  Subscription selected =
      app->aether()
          ->SelectClient(
              root,
              serve ? "rendezvous-service-v1" : "rendezvous-demo-peer-v1")
          .result_event()
          .Subscribe([&](auto const& result) {
            if (result) {
              client = result.value();
            } else {
              failed = true;
            }
          });
  if (!Wait(*app, [&] { return client || failed; }, 35) || failed) {
    return 1;
  }
  if (serve) {
    auto port = static_cast<std::uint16_t>(std::stoul(argv[2]));
    auto seconds = argc > 3 ? std::stoul(argv[3]) : 0;
    RendezvousService service{AeContext{*client}, client.Load(),
                              Address{IpV4Addr{{0, 0, 0, 0}}}, port};
    client.Save();
    app->aether().Save();
    auto metadata =
        Format("RENDEZVOUS_READY uid={} port={} profile={}", client->uid(),
               service.port(), static_cast<unsigned>(kDefaultCryptoLibProfile));
    std::ofstream{"rendezvous.info"} << metadata << '\n';
    std::cout << metadata << std::endl;
    auto until =
        std::chrono::steady_clock::now() + std::chrono::seconds{seconds};
    auto checkpoint = std::chrono::steady_clock::now();
    while (!stopping &&
           (!seconds || std::chrono::steady_clock::now() < until)) {
      auto wakeup = app->Update(Now());
      app->WaitUntil(std::min(wakeup, Now() + std::chrono::milliseconds{20}));
      if (std::chrono::steady_clock::now() - checkpoint >
          std::chrono::seconds{5}) {
        client.Save();
        app->aether().Save();
        checkpoint = std::chrono::steady_clock::now();
      }
    }
    client.Save();
    app->aether().Save();
    std::cout << "RENDEZVOUS_STOP registrations="
              << service.registered_sockets() << std::endl;
    return 0;
  }
  if (argc < 8) {
    return 2;
  }
  auto mode = std::string{argv[5]};
  if (mode != "standard" && mode != "dual") {
    return 2;
  }
  PeerSettings settings;
  settings.app_id = Uid::FromString("a89d9189-9e39-4a22-ae70-112812720103");
  settings.services = {DemoService()};
  settings.discovery = false;
  settings.rendezvous = RendezvousSettings{
      ParseUid(argv[2]),
      {ParsePublicIpv4(argv[3]).value(),
       static_cast<std::uint16_t>(std::stoul(argv[4]))},
      mode != "dual",
      mode == "dual"};
  client->ConfigurePeer(settings);
  if (!Wait(*app, [&] { return client->peer_identity().certified; }, 30)) {
    return 3;
  }
  client.Save();
  app->aether().Save();
  auto metadata = Format("PEER_READY uid={} mode={}", client->uid(), mode);
  std::ofstream{"peer.info"} << metadata << '\n';
  std::cout << metadata << std::endl;
  auto seconds = static_cast<unsigned>(std::stoul(argv[7]));
  (void)client->cloud_connection();
  StreamRoutePolicy policy{false, false, false, true, true};
  if (std::string{argv[6]} == "-") {
    std::map<Uid, Echo> echoes;
    Subscription incoming =
        client->message_stream_manager().new_port_event().Subscribe(
            [&](P2pPortHandle& handle) {
              if (!handle || handle.stream_id() != 2000 ||
                  handle.service() != DemoService() || echoes.size() >= 8) {
                return;
              }
              auto uid = handle.destination();
              auto stream = std::make_unique<P2pStream>(
                  AeContext{*client}, client.Load(), uid, std::move(handle),
                  RequestPolicy::MainServer{}, policy);
              auto* ptr = stream.get();
              auto received = ptr->out_data_event().Subscribe(
                  [ptr](DataBuffer const& data) {
                    ptr->Write(DataBuffer{data});
                  });
              echoes.emplace(uid, Echo{std::move(stream),
                                       Subscription{std::move(received)}});
            });
    Wait(*app, [] { return false; }, seconds);
    for (auto const& [uid, echo] : echoes) {
      auto stats = echo.stream->statistics();
      std::cout << Format("ECHO_RESULT peer={} cloud={} hole={}", uid,
                          stats[0].sent_messages, stats[3].sent_messages)
                << std::endl;
    }
    return echoes.empty() ? 4 : 0;
  }
  auto target = ParseUid(argv[6]);
  StreamDefinition stream;
  stream.id = 2000;
  stream.name = "rendezvous-demo";
  stream.destination = target;
  stream.service = DemoService();
  stream.routing = policy;
  client->ConfigureStreams({stream});
  auto* output = client->streams().Find(2000);
  unsigned replies{};
  DataBuffer payload{1, 3, 5, 7};
  Subscription received =
      output->out_data_event().Subscribe([&](DataBuffer const& data) {
        if (data == payload) {
          ++replies;
        }
      });
  auto connected = [&] {
    bool standard = false, first = false, second = false;
    for (auto const& info : client->peer_transport()->registry().clients()) {
      if (info.uid != target) {
        continue;
      }
      for (auto const& path : info.paths) {
        if (!path.connected || path.route != PeerRoute::kHolePunch) {
          continue;
        }
        standard |= path.punch_lane == PunchLane::kStandard;
        first |= path.punch_lane == PunchLane::kFirst;
        second |= path.punch_lane == PunchLane::kSecond;
      }
    }
    return mode == "standard" ? standard : first && second;
  };
  if (!Wait(*app, connected, seconds)) {
    std::cerr << "Hole punching did not establish every requested lane; "
                 "registered_sockets="
              << client->rendezvous_client()->registered_sockets() << '\n';
    for (auto const& info : client->peer_transport()->registry().clients()) {
      if (info.uid != target) {
        continue;
      }
      for (auto const& path : info.paths) {
        std::cerr << Format(
                         "PATH route={} lane={} connected={} local={} "
                         "remote={} pings={} pongs={}",
                         static_cast<unsigned>(path.route),
                         static_cast<unsigned>(path.punch_lane), path.connected,
                         path.local, path.remote, path.statistics.probes_sent,
                         path.statistics.probes_received)
                  << '\n';
      }
    }
    return 7;
  }
  auto cloud_before = output->statistics()[0].sent_messages;
  auto presence = client->GetPeerPresence(target);
  if (presence.state != PeerPresenceState::kOnline ||
      !presence.IsOnlineVia(OnlineType::kHolePunching)) {
    return 10;
  }
  auto before = replies;
  for (unsigned i = 0; i < 20; ++i) {
    output->Write(DataBuffer{payload});
    auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds{60};
    while (std::chrono::steady_clock::now() < deadline) {
      auto wakeup = app->Update(Now());
      app->WaitUntil(std::min(wakeup, Now() + std::chrono::milliseconds{2}));
    }
  }
  if (!Wait(*app, [&] { return replies == before + 20; }, 5)) {
    return 8;
  }
  auto stats = output->statistics();
  if (cloud_before != 0 || stats[0].sent_messages != 0 ||
      stats[3].sent_messages != 20) {
    return 9;
  }
  std::cout << Format(
                   "PUNCH_OK mode={} replies={} cloud_before={} cloud_after={} "
                   "hole={} rtt_us={} online_types={}",
                   mode, replies - before, cloud_before, stats[0].sent_messages,
                   stats[3].sent_messages, stats[3].rtt_us.value_or(0),
                   static_cast<unsigned>(presence.online_types))
            << std::endl;
  client.Save();
  app->aether().Save();
  return 0;
}
}  // namespace ae::examples::peer_rendezvous
#endif
int main(int argc, char** argv) {
#if AE_SUPPORT_P2P && AE_SUPPORT_HOLE_PUNCH && AE_ENABLE_STREAM_HIERARCHY
  if (argc >= 3 &&
      (std::string{argv[1]} == "serve" || std::string{argv[1]} == "peer")) {
    return ae::examples::peer_rendezvous::Run(argc, argv);
  }
#else
  static_cast<void>(argc);
  static_cast<void>(argv);
#endif
  std::cerr << "Usage: peer-rendezvous serve PORT [SECONDS]\n"
               "       peer-rendezvous peer RV_UID RV_IP RV_PORT "
               "standard|dual PEER_UID|- SECONDS\n";
  return 2;
}
