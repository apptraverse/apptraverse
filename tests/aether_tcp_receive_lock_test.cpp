#include "aether/transport/system_sockets/tcp/tcp.h"

#if defined(SYSTEM_SOCKET_TCP_TRANSPORT_ENABLED)

#include <chrono>
#include <future>
#include <iostream>
#include <thread>
#include <vector>

namespace {

struct TestContext : ae::Env {
  void* find_component(ae::EnvId id) noexcept override {
    if (id == ae::EnvTypeId<ae::TaskScheduler>::value) return &scheduler;
    if (id == ae::EnvTypeId<ae::EventSystem>::value) return &events;
    return nullptr;
  }

  ae::TaskScheduler scheduler;
  ae::EventSystem events;
};

class TestTcpStream final : public ae::tcp_internal::TcpBase {
 public:
  explicit TestTcpStream(TestContext const& context) : TcpBase{context, {}} {}

  void Receive(ae::DataBuffer& input) {
    OnRecvData(ae::Span{input.data(), input.size()});
  }

  ae::WriteAction& Write(ae::DataBuffer&&) override { return FailedWrite(); }

 private:
  void Disconnect() override {}
};

ae::DataBuffer Frame(ae::DataBuffer const& payload) {
  ae::DataBuffer bytes;
  ae::VectorBuffer<ae::PacketSize> writer{bytes};
  writer.Write(ae::seri::SizeWriteTag{payload.size()});
  writer.Write(ae::seri::DataWriteTag{payload.data(), payload.size()});
  return bytes;
}

}  // namespace

int main() {
  using namespace std::chrono_literals;
  TestContext context;
  TestTcpStream stream{context};
  std::vector<ae::DataBuffer> const expected{{1, 2}, {3, 4, 5}, {6}};
  auto initial = Frame(expected[0]);
  auto split = Frame(expected[1]);
  initial.insert(initial.end(), split.begin(), split.end() - 1);
  ae::DataBuffer continuation{split.back()};
  auto final = Frame(expected[2]);
  continuation.insert(continuation.end(), final.begin(), final.end());

  std::promise<bool> start_receive;
  auto may_receive = start_receive.get_future();
  std::promise<void> receive_returned;
  auto receive_finished = receive_returned.get_future();
  std::thread producer{[&] {
    if (may_receive.get()) {
      stream.Receive(continuation);
      receive_returned.set_value();
    }
  }};

  std::vector<ae::DataBuffer> delivered;
  bool concurrent_receive_completed = false;
  ae::Subscription subscription = stream.out_data_event().Subscribe(
      [&](ae::DataBuffer const& packet) {
        delivered.push_back(packet);
        if (delivered.size() != 1) return;
        start_receive.set_value(true);
        // The poller must be able to feed the collector while a subscriber runs.
        concurrent_receive_completed = receive_finished.wait_for(2s) ==
                                       std::future_status::ready;
      });

  stream.Receive(initial);
  context.scheduler.Update();
  auto const first_packet_delivered = delivered.size() == 1 &&
                                     delivered.front() == expected.front();
  if (delivered.empty()) start_receive.set_value(false);
  producer.join();
  context.scheduler.Update();
  context.scheduler.Update();

  if (!concurrent_receive_completed) {
    std::cerr << "TCP receive blocked during synchronous packet publication\n";
    return 1;
  }
  if (!first_packet_delivered || delivered != expected) {
    std::cerr << "TCP receive lost packet boundaries, ordering, or delivery\n";
    return 1;
  }
  return 0;
}

#else

int main() { return 77; }

#endif
