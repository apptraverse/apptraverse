#pragma once
#include <filesystem>
#include <string>
#include "editor_model.h"
#include "apptraverse/shared_graph.h"

namespace apptraverse::example::shared_editor {
struct EditorUserTransfer {
  SharedGraphSnapshot document;
  std::vector<SharedEventStamp> authors;
  std::uint64_t checkpoint_us{};
};
// Check origin references against the matching S0 supply without inserting
// BACKING objects into the portable USER graph.
bool ValidateEditorUserGraph(SharedGraphSnapshot const&);
// Ordinary native compressed user.bin, containing the portable document graph
// and shared authorship metadata. No SessionRoot, SDK/account secret or LOCAL
// delivery subtree is exported. These functions never open a network adapter.
bool ExportEditorUser(Document const&, std::filesystem::path const& directory,
                      std::string& error);
bool ReadEditorUser(std::filesystem::path const& directory, EditorUserTransfer&,
                    std::string& error);
// Merge retained native Events into the same document. Preflight uses disposable
// native Domains before touching the destination. Existing endpoint/account and
// LOCAL pending/ACK state belong to the destination and remain its own.
bool MergeEditorUser(Document& destination, ae::IDomainStorage& storage,
                      EditorUserTransfer const&, std::string& error);
}  // namespace apptraverse::example::shared_editor
