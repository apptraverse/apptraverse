#include "network.h"
#include <atomic>
#include <chrono>
#include <emscripten.h>
#include <mutex>
#include <random>
#include <thread>

namespace {
using namespace update_lab;
constexpr unsigned protocol = 0x534e0001;
std::mutex lock;
std::string endpoint;
std::optional<Frame> pending, response;
std::atomic<bool> ready{};
std::atomic<bool> failed{};
std::uint64_t next_id{};
std::thread worker;
void Run() {
  AetherPeer peer{"/note-identity/peer", "simplenote-console"};
  peer.Receive([&](std::string const& source, Frame frame) {
    std::scoped_lock guard{lock};
    if (source != endpoint || !pending || pending->request != frame.request ||
        frame.protocol != protocol) return;
    response = std::move(frame);
    pending.reset();
  });
  auto next = std::chrono::steady_clock::now();
  while (!peer.failed()) {
    peer.Tick();
    ready = !peer.Endpoint().empty();
    if (ready && std::chrono::steady_clock::now() >= next) {
      std::scoped_lock guard{lock};
      if (pending) peer.Send(endpoint, *pending);
      next = std::chrono::steady_clock::now() + std::chrono::seconds{1};
    }
    std::this_thread::sleep_for(std::chrono::milliseconds{10});
  }
  failed = true;
}
}
extern "C" {
EMSCRIPTEN_KEEPALIVE int NoteStart(char const* uid) {
  if (worker.joinable() || !uid || std::string_view{uid}.size() != 36) return 0;
  endpoint = uid;
  std::random_device random;
  next_id = (std::uint64_t{random()} << 32) | random();
  worker = std::thread{Run};
  return 1;
}
EMSCRIPTEN_KEEPALIVE int NoteReady() { return failed ? -1 : ready ? 1 : 0; }
EMSCRIPTEN_KEEPALIVE int NoteSend(unsigned op, std::uint8_t const* begin, unsigned size) {
  std::scoped_lock guard{lock};
  if (pending || response || size > 96 * 1024) return 0;
  pending = Frame{protocol, op, "", 0, Bytes{begin, begin + size}, next_id++};
  return 1;
}
EMSCRIPTEN_KEEPALIVE int NoteRead(std::uint8_t* out, unsigned max) {
  std::scoped_lock guard{lock};
  if (!response || response->payload.size() + 1 > max) return 0;
  out[0] = response->kind == 90 ? 1 : 0;
  std::copy(response->payload.begin(), response->payload.end(), out + 1);
  auto size = response->payload.size() + 1;
  response.reset();
  return static_cast<int>(size);
}
EMSCRIPTEN_KEEPALIVE void NoteCancel() {
  std::scoped_lock guard{lock};
  pending.reset();
  response.reset();
}
}
int main() { return 0; }
