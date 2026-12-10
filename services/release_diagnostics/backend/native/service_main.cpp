#include "service.h"
#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <thread>

namespace {
volatile std::sig_atomic_t stop = 0;
void Stop(int) { stop = 1; }
}
int main(int argc, char** argv) {
  if (argc < 5) {
    std::cerr << "Usage: simplenote_service STATE BOOTSTRAP_FILE BACKUP_DIR BACKUP_SECONDS [REPLICA_DIR...]\n";
    return 2;
  }
  using namespace note;
  using Clock = std::chrono::steady_clock;
  fs::path root = argv[1];
  update_lab::FileLock lock{root / "service.lock"};
  update_lab::FileLock identity{root / "aether.lock"};
  if (!lock.acquired() || !identity.acquired()) return 2;
  std::vector<fs::path> replicas;
  for (int i = 5; i < argc; ++i) replicas.emplace_back(argv[i]);
  try {
    auto interval = std::chrono::seconds{std::stoul(argv[4])};
    auto retention = std::getenv("BACKUP_RETAIN");
    auto keep = retention ? std::stoul(retention) : 8;
    Service service{root / "store", std::move(replicas), argv[2]};
    if (!service.StartupReady()) { std::cerr << service.StartupError() << '\n'; return 2; }
    update_lab::AetherPeer peer{root / "aether", "apptraverse-note-storage"};
    bool trace = std::getenv("SIMPLENOTE_TRACE") != nullptr;
    struct Receipt { Frame frame; Clock::time_point time; };
    std::map<std::string, Receipt> receipts;
    peer.Receive([&](auto const& from, Frame request) {
      if (request.protocol != protocol) return;
      auto now = Clock::now();
      auto previous = receipts.find(from);
      if (previous != receipts.end() && previous->second.frame.request == request.request) {
        peer.Send(from, previous->second.frame);
        return;
      }
      auto kind = request.kind;
      auto reply = service.Handle(from, std::move(request));
      if (trace) std::cout << "Operation " << kind << " reply " << reply.kind << std::endl;
      if (receipts.size() >= 256) {
        auto oldest = std::min_element(receipts.begin(), receipts.end(),
            [](auto const& a, auto const& b) { return a.second.time < b.second.time; });
        receipts.erase(oldest);
      }
      receipts.insert_or_assign(from, Receipt{reply, now});
      peer.Send(from, std::move(reply));
    });
    std::signal(SIGINT, Stop);
    std::signal(SIGTERM, Stop);
    auto backup_at = Clock::now() + interval;
    auto trace_at = Clock::now();
    bool announced = false;
    while (!stop && !peer.failed()) {
      peer.Tick();
      if (trace && Clock::now() >= trace_at) {
        std::cout << peer.Diagnostics() << std::endl;
        trace_at = Clock::now() + std::chrono::seconds{15};
      }
      if (!announced && !peer.Endpoint().empty()) {
        auto endpoint = peer.Endpoint();
        if (!update_lab::AtomicWrite(root / "endpoint.txt", Bytes(endpoint.begin(), endpoint.end()))) return 2;
        std::cout << "ENDPOINT " << endpoint << std::endl;
        announced = true;
      }
      if (interval.count() && Clock::now() >= backup_at) {
        if (!service.Backup(argv[3], keep)) std::cerr << "Backup failed\n";
        backup_at = Clock::now() + interval;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds{8});
    }
    return peer.failed() ? 1 : 0;
  } catch (std::exception const& error) {
    std::cerr << error.what() << '\n';
    return 2;
  }
}
