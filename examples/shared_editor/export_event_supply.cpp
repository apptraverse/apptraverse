#include <filesystem>
#include <iostream>
#include <string_view>
#include <vector>

#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/noninteractive_crt.h"

namespace apptraverse::example::shared_editor {
ae::ObjId BuildEditorSessionEventBacking(ae::RamDomainStorage&);
ae::ObjId BuildEditorPushEventBacking(ae::RamDomainStorage&);
ae::ObjId BuildEditorMailboxEventBacking(ae::RamDomainStorage&);
ae::ObjId AuthorEditorUpdateEventSupply(ae::RamDomainStorage&);
}  // namespace apptraverse::example::shared_editor

namespace {
bool Export(char const* path, std::string_view name, std::string_view guard,
            ae::ObjId (*build)(ae::RamDomainStorage&)) {
  ae::RamDomainStorage backing;
  auto const root = build(backing);
  auto const objects = apptraverse::CollectStoredObjectIds(backing);
  std::vector<ae::ObjId> constants{objects.begin(), objects.end()};
  return root.is_valid() && backing.IsConstantObject(root) &&
         apptraverse::WriteEmbeddedDistilledSupplyHeader(
             std::filesystem::path{path}, name, guard, root, constants,
             backing, objects);
}
}  // namespace

int main(int argc, char** argv) {
  using namespace apptraverse::example::shared_editor;
  apptraverse::EnableNoninteractiveCrt();
  if (argc < 3 || argc > 5) {
    std::cerr << "Usage: apptraverse_shared_editor_event_supply_exporter "
                 "SESSION_HEADER PUSH_HEADER [MAILBOX_HEADER [UPDATE_HEADER]]\n";
    return 2;
  }
  if (!Export(argv[1], "shared_editor_session_events",
              "APPTRAVERSE_SHARED_EDITOR_SESSION_EVENT_SUPPLY_H_",
              BuildEditorSessionEventBacking) ||
      !Export(argv[2], "shared_editor_push_events",
              "APPTRAVERSE_SHARED_EDITOR_PUSH_EVENT_SUPPLY_H_",
              BuildEditorPushEventBacking) ||
      (argc >= 4 && !Export(argv[3], "shared_editor_mailbox_events",
                           "APPTRAVERSE_SHARED_EDITOR_MAILBOX_EVENT_SUPPLY_H_",
                           BuildEditorMailboxEventBacking)) ||
      (argc >= 5 && !Export(argv[4], "editor_update_events",
                           "APPTRAVERSE_SHARED_EDITOR_UPDATE_EVENT_SUPPLY_H_",
                           AuthorEditorUpdateEventSupply))) {
    std::cerr << "Could not export the SharedEditor Event supply\n";
    return 1;
  }
}
