#include "apptraverse/managed_ipc.h"

#include <cstdio>

using namespace apptraverse::managed;

int main() {
  IpcMultiplexer mux;
  Command command;
  std::uint64_t revision = 0;
  std::string result;
  while (mux.Read(*stdin, command) == ReadResult::Command) {
    if (command.operation == Operation::Initialize)
      result.assign(command.data.bytes.begin(), command.data.bytes.end());
    if (command.operation == Operation::AetherEvent) {
      auto const& event = command.event;
      if (event.name == "child" && !event.id) {
        if (!mux.Request({1, AetherMethod::Balance, event.result}) ||
            !mux.Request({2, AetherMethod::QueueLimit, event.result, {}, 32}) ||
            !mux.Request({3, AetherMethod::Connections, event.result, {}, 4})) return 1;
      }
      result += std::to_string(event.id) + " " + event.actor + " " +
                event.name + " " + event.result + "\n";
    }
    if (!mux.WriteCheckpoint(*stdout, command.operation == Operation::Initialize,
                             {result.begin(), result.end()}) ||
        !ReadCommit(*stdin, ++revision)) return 1;
    if (command.operation == Operation::Stop) return 0;
  }
  return 1;
}
