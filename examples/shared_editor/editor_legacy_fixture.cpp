// Separate executable: registers the actual pre-account SessionRoot S0 class,
// rather than teaching the current reader to manufacture an old-format buffer.
#include "editor_model.h"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include "apptraverse/object_serialization.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_sync.h"
#include "apptraverse/single_file_user_storage.h"

using namespace apptraverse;
using namespace apptraverse::example::shared_editor;
namespace {
class LegacyRoot : public NodeFor<LegacyRoot> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::SessionRoot",
                           LegacyRoot, Node, 0)
 protected:
  LegacyRoot() = default;
 public:
  explicit LegacyRoot(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(endpoint), AE_MMBR(document), AE_MMBR(joining_host),
                    AE_MMBR(expected), AE_MMBR(undo), AE_MMBR(redo))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, endpoint, document, joining_host, expected, undo, redo);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, endpoint, document, joining_host, expected, undo, redo);
  }
  std::string endpoint, joining_host;
  Document::ptr document;
  ae::ObjId expected;
  std::vector<ae::ObjId> undo, redo;
};
APPTRAVERSE_REGISTER(LegacyRoot);
class Disconnected final : public IByteLink {
 public:
  void SetReceiver(Receiver) override {}
  bool Send(std::string const&, std::vector<std::uint8_t> const&) override { return false; }
  LinkAvailability Availability(std::string const&) const override { return LinkAvailability::Unknown; }
};
}
int main(int argc, char** argv) {
  if (argc != 2) return 2;
  EnsureEditorRegistration();
  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  auto descriptor = SharedLinkDescriptor::ptr::Create(ae::CreateWith{domain});
  descriptor->endpoint_uid = "A";
  InitializeRuntimeNode(*descriptor);
  auto document = CreateDocument(domain, {descriptor}, "A", "Legacy owner");
  Disconnected link;
  SharedSyncRuntime sync{domain, storage, link, "A", [] { return true; }};
  sync.RegisterNode(document);
  auto event = ReplaceEvent::ptr::Create(ae::CreateWith{domain});
  if (!document->PrepareReplace(*event, 0, 0, "legacy \xF0\x9F\x8C\x8D", "A")) return 3;
  if (!sync.CommitLocal(document.id(), event, 100)) return 4;
  auto root = LegacyRoot::ptr::Create(ae::CreateWith{domain}.with_id(ae::ObjId{0x7e000001}));
  root->endpoint = "A"; root->document = document; root->undo = {event.id()};
  InitializeRuntimeNode(*root);
  ae::RamDomainStorage saved;
  SavePersistedObjectGraphToRam(*root, saved);
  if (!SaveUserStorageFile(saved, std::filesystem::u8path(argv[1]))) return 5;
  std::cout << "PASS actual pre-account SessionRoot S0 writer\n";
}
