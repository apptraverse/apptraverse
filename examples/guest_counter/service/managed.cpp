#include "worker.h"
#include "apptraverse/managed_ipc.h"
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace guest_counter {
namespace ipc = apptraverse::managed;
namespace {

class ManagedHost : public ipc::IpcMultiplexer {
 public:
  static constexpr bool kOnDemandRooms = false;
  bool StartControl() {
    control = Adapters({}).transport;
    return control != nullptr;
  }
  void SetReceiver(IByteLink::Receiver receive) { control->SetReceiver(std::move(receive)); }
  void Service(ConnectionTime) {}
  bool SetRoom(std::string const& key, std::vector<std::string> peers, ipc::InboxRules rules, bool) {
    return ipc::IpcMultiplexer::SetRoom(key, std::move(peers), std::move(rules));
  }
  std::optional<bool> VerifyParticipants(std::string const& peer, std::string const& target,
                                         std::map<std::string, std::string> const& registrations) {
    return registrations.contains(peer) && registrations.contains(target);
  }
  void Send(std::string const& peer, Bytes const& bytes) { control->Send(peer, bytes); }
  bool Denied(std::string const& key) { return Status(key) == ipc::BindingStatus::Denied; }
  auto Transport(std::string const& key) { return Adapters(key).transport; }
  std::unique_ptr<IConnectionTransport> control;
};

class Worker : public service::Worker<ManagedHost> {
 public:
  bool Exchange(ipc::Command& command, std::FILE& output) {
    auto& mux = Mux();
    auto initial = command.operation == ipc::Operation::Initialize;
    if (initial && !Start(command.data.bytes)) return false;
    auto now = ReadConnectionTime();
    if (command.operation == ipc::Operation::AetherEvent) {
      auto const& event = command.event;
      if (event.actor == mux.Endpoint({}) && event.id == 0 && event.name == "child")
        Registered(event.result);
    }
    if (command.operation == ipc::Operation::Deliver) {
      bool delivered = false;
      auto channel = mux.Open(command.channel);
      if (!channel || !channel->Submit(std::move(command.data), [&](bool ok) { delivered = ok; }))
        return false;
      if (command.channel.empty()) {
        mux.control->Service(now);
      } else {
        auto* room = Replica(command.channel);
        if (!room) return false;
        room->Transport().Service(now);
      }
      if (!delivered) return false;
    }
    if (!Tick()) return false;
    Bytes state;
    return Save(state) && mux.WriteCheckpoint(output, initial, state);
  }
};
}  // namespace
}  // namespace guest_counter

int main() {
  namespace ipc = apptraverse::managed;
#ifdef _WIN32
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
  auto* output = _fdopen(_dup(_fileno(stdout)), "wb");
  if (!output || _dup2(_fileno(stderr), _fileno(stdout)) < 0) return 1;
#else
  auto* output = fdopen(dup(STDOUT_FILENO), "wb");
  if (!output || dup2(STDERR_FILENO, STDOUT_FILENO) < 0) return 1;
#endif
  guest_counter::RegisterModel();
  (void)&guest_counter::g_apptraverse_registrar_RoomRoot;
  guest_counter::Worker worker;
  ipc::Command command;
  std::uint64_t revision = 1;
  while (worker.Mux().Read(*stdin, command) == ipc::ReadResult::Command) {
    if (!worker.Exchange(command, *output) || !ipc::ReadCommit(*stdin, revision++)) return 1;
    if (command.operation == ipc::Operation::Stop) return 0;
  }
  return 1;
}
