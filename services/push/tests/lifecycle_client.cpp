#include "editor_push.h"
#include "apptraverse/push_protocol.h"
#include <iostream>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

using namespace apptraverse;
using namespace apptraverse::example::shared_editor;

// Test-only process pipe. The parent chooses the connection identity. The wire
// contains only the normal Push frames, never an asserted sender from a packet.
class Pipe final : public IConnectionTransport {
  std::string uid;
  Receiver reply;
 public:
  explicit Pipe(std::string id) : uid(std::move(id)) {}
  void SetReceiver(Receiver) override {}
  bool ConfigureRawService(std::string const&, Receiver receiver, std::function<void()>) override {
    reply = std::move(receiver);
    return true;
  }
  bool Send(std::string const& service, push::Bytes const& bytes) override {
    std::cout.write(reinterpret_cast<char const*>(bytes.data()), bytes.size()).flush();
    push::Bytes response(6);
    if (!std::cin.read(reinterpret_cast<char*>(response.data()), 6)) return false;
    auto size = (response[4] << 8) | response[5];
    if (size < 17 || size > push::kMaxFrame) return false;
    response.resize(size);
    if (!std::cin.read(reinterpret_cast<char*>(response.data() + 6), size - 6)) return false;
    reply(service, response);
    return true;
  }
  LinkAvailability Availability(std::string const&) const override { return LinkAvailability::Online; }
  void Service(ConnectionTime) override {}
  void NetworkChanged(NetworkObservation) override {}
  bool Ready() const override { return true; }
  TransportPhase Phase() const override { return TransportPhase::Connected; }
  std::string const& EndpointId() const override { return uid; }
  std::string Name() const override { return "local-push-probe"; }
  bool WatchPeer(std::string const&) override { return true; }
};

int main(int argc, char** argv) {
  if (argc != 5) return 2;
#ifdef _WIN32
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
#endif
  std::string grant, value;
  if (!std::getline(std::cin, grant) || !std::getline(std::cin, value)) return 2;
  Pipe pipe(argv[1]);
  EditorPush push(pipe, argv[2], argv[3]);
  std::string op = argv[4];
  int result = -1;
  auto finish = [&](PushResult response) { result = response.ok ? 0 : 4; };
  push.Authorize(std::move(grant), [&](PushResult auth) {
    if (!auth.ok) { result = 5; return; }
    if (op == "register") push.Register("fcm", std::move(value), finish);
    else if (op == "notify") push.Notify(value, finish);
    else if (op == "remove") push.Remove("fcm", finish);
    else if (op == "configure") push.Configure("fcm", std::move(value), finish);
    else result = 2;
  });
  for (unsigned step = 0; step < 68 && result < 0; ++step)
    push.Service(ReadConnectionTime().monotonic_us);
  return result < 0 ? 3 : result;
}
