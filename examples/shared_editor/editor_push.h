#pragma once
#include <functional>
#include <memory>
#include <string>
#include "apptraverse/connection_runtime.h"
#include "aether-objects/obj/obj_id.h"

namespace apptraverse::example::shared_editor {
struct PushResult { bool ok{}; std::string public_value; };
// Runtime-only scoped service capability. Neither credentials nor grants enter
// the application graph/publication. Calls and Service belong to one worker.
class EditorPush {
 public:
  using Completion = std::function<void(PushResult)>;
  EditorPush(IConnectionTransport&, std::string service_uid, std::string application);
  ~EditorPush();
  void Service(std::uint64_t now_us);
  void Authorize(std::string grant, Completion);
  void Configure(std::string provider, std::string credentials, Completion,
                 std::string operation = {});
  void Register(std::string provider, std::string address, Completion);
  void Remove(std::string provider, Completion);
  void Notify(std::string target_uid, Completion);
  void Wake(ae::ObjId document, std::string target_uid, Completion);
  void Status(std::string provider, Completion);
 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}
