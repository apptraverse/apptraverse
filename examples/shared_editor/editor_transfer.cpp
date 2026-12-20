#include "editor_transfer.h"
#include "editor_endpoint.h"
#include <algorithm>
#include <set>

#include "apptraverse/object_serialization.h"
#include "apptraverse/single_file_user_storage.h"

namespace apptraverse::example::shared_editor {
namespace {
constexpr ae::ObjId kPackageId{0x7e000003};
class PortableUserPackage : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::PortableUserPackage",
                           PortableUserPackage, ae::Obj, 0)
 protected:
  PortableUserPackage() = default;
 public:
  explicit PortableUserPackage(ae::ObjProp prop) : Obj{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(document), AE_MMBR(authors), AE_MMBR(checkpoint_us))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) { d(base_, document, authors, checkpoint_us); }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const { d(base_, document, authors, checkpoint_us); }
  SharedGraphSnapshot document;
  std::vector<SharedEventStamp> authors;
  std::uint64_t checkpoint_us{};
};
APPTRAVERSE_REGISTER(PortableUserPackage);

bool Fail(std::string& error, char const* message) { error = message; return false; }
EventRecord const* FindRecord(Document const& document, ae::ObjId id) {
  auto found = std::find_if(document.journal.begin(), document.journal.end(),
      [id](auto const& record) { return record.event.id() == id; });
  return found == document.journal.end() ? nullptr : &*found;
}
bool SameNativeRoot(ae::Obj const& left, ae::Obj const& right) {
  SharedGraphSnapshot a, b;
  if (!CaptureSharedGraph(left, a) || !CaptureSharedGraph(right, b)) return false;
  auto const first = a.layers.find(a.root_id), second = b.layers.find(b.root_id);
  return first != a.layers.end() && second != b.layers.end() && first->second == second->second;
}
bool MergeEvents(Document& destination, Document const& source,
                 ae::IDomainStorage& storage,
                 std::string& error) {
  if (destination.obj_id != source.obj_id || destination.base.id() != source.base.id())
    return Fail(error, "USER belongs to a different document or historical base");
  if (!SameNativeRoot(*destination.base, *source.base))
    return Fail(error, "USER historical base differs; a host checkpoint is required");
  // Check equal Event IDs before native import reuses known loaded objects.
  for (auto const& record : source.journal) {
    if (auto const* known = FindRecord(destination, record.event.id())) {
      if (known->order.timestamp_us != record.order.timestamp_us ||
          !SameNativeRoot(*known->event, *record.event))
        return Fail(error, "USER Event identity conflicts with the destination");
    }
  }
  for (auto const& record : source.journal) {
    if (FindRecord(destination, record.event.id())) continue;
    // Import each Event as the native root. Loading an already-known Document
    // deliberately keeps its live edges, so that root cannot hydrate a newly
    // stored journal member that is not attached to the live graph yet.
    SharedGraphSnapshot event_graph;
    ae::Ptr<ae::Obj> held;
    if (!CaptureSharedGraph(*record.event, event_graph) ||
        !ImportSharedGraphNewObjects(event_graph, *destination.domain, storage, held))
      return Fail(error, "Could not import the native USER Event");
    if (!held || ae::Registry::GetRegistry().GenerationDistance(
          Event::kClassId, held->GetClassId()) < 0)
      return Fail(error, "USER journal contains an invalid Event");
    Event::ptr event{destination.domain, record.event.id(), {}, held};
    if (!destination.TryInsertJournalEvent({event, record.order, SystemUtcMicros()}))
      return Fail(error, "USER journal cannot merge with the destination");
  }
  return true;
}
bool ValidateAuthors(Document const& source, EditorUserTransfer const& transfer) {
  std::set<ae::ObjId> ids;
  std::set<std::pair<std::string, std::uint64_t>> indexes;
  for (auto const& stamp : transfer.authors) {
    auto const* record = FindRecord(source, stamp.event_id);
    if (!stamp.is_valid() || !record || record->order.timestamp_us != stamp.timestamp_us ||
        !ids.insert(stamp.event_id).second ||
        !indexes.emplace(stamp.author_uid, stamp.index).second) return false;
  }
  return true;
}
}  // namespace

bool ExportEditorUser(Document const& document, std::filesystem::path const& directory,
                      std::string& error) {
  error.clear();
  if (!document.local_state.is_valid()) return Fail(error, "Document LOCAL is not initialized");
  if (std::filesystem::exists(EditorReplicaCheckpointDirectory(directory) / "user.bin"))
    return Fail(error, "Export destination is an editor replica");
  if (std::filesystem::exists(directory / "user.bin")) {
    EditorUserTransfer previous;
    std::string ignored;
    if (!ReadEditorUser(directory, previous, ignored))
      return Fail(error, "Export destination contains private or unrelated USER state");
  }
  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  auto package = PortableUserPackage::ptr::Create(ae::CreateWith{domain}.with_id(kPackageId));
  if (!CaptureSharedGraph(document, package->document))
    return Fail(error, "Could not capture portable native USER");
  package->authors = document.local_state->stream_events;
  package->checkpoint_us = document.local_state->checkpoint_us;
  ae::RamDomainStorage saved;
  SavePersistedObjectGraphToRam(*package, saved);
  if (!SaveUserStorageFile(saved, directory)) return Fail(error, "Could not save portable USER");
  return true;
}

bool ReadEditorUser(std::filesystem::path const& directory, EditorUserTransfer& output,
                    std::string& error) {
  error.clear();
  EnsureEditorRegistration();
  ae::RamDomainStorage storage;
  if (!LoadUserStorageFile(storage, directory) || storage.state.empty())
    return Fail(error, "Could not read portable USER");
  ae::Domain domain{storage};
  ae::DomainGraph graph{&domain};
  auto held = graph.LoadRoot(kPackageId);
  if (!held || held->GetClassId() != PortableUserPackage::kClassId)
    return Fail(error, "Not an editor portable USER package");
  auto const* package = held.as<PortableUserPackage>();
  auto checked = package->document;
  if (!ResolveEditorUserEventOrigins(checked) ||
      !ValidateSharedGraphSnapshot(checked, Document::kClassId))
    return Fail(error, "Invalid native document in USER");
  output = {package->document, package->authors, package->checkpoint_us};
  return true;
}

bool MergeEditorUser(Document& destination, ae::IDomainStorage& storage,
                      EditorUserTransfer const& transfer, std::string& error) {
  error.clear();
  if (!destination.local_state.is_valid() || transfer.checkpoint_us != 0 ||
      destination.local_state->checkpoint_us != 0)
    return Fail(error, "A checkpointed document requires host snapshot reconciliation");
  auto checked = transfer.document;
  if (destination.obj_id != checked.root_id ||
      !ResolveEditorUserEventOrigins(checked) ||
      !ValidateSharedGraphSnapshot(checked, Document::kClassId))
    return Fail(error, "USER does not match the open native document");
  ae::RamDomainStorage source_storage;
  source_storage.state = std::move(checked.layers);
  ae::Domain source_domain{source_storage};
  ae::DomainGraph source_graph{&source_domain, ae::GraphSerializationScope::NetworkShared};
  auto source_held = source_graph.LoadRoot(transfer.document.root_id);
  if (!source_held || source_held->GetClassId() != Document::kClassId)
    return Fail(error, "Could not load the portable native document");
  auto const& source = *source_held.as<Document>();
  if (!ValidateAuthors(source, transfer)) return Fail(error, "Invalid USER authorship metadata");
  for (auto const& stamp : transfer.authors)
    if (!destination.local_state->CanRememberStamp(stamp))
      return Fail(error, "USER authorship conflicts with destination LOCAL");

  SharedGraphSnapshot current;
  if (!CaptureSharedGraph(destination, current)) return Fail(error, "Could not preflight destination USER");
  ae::RamDomainStorage trial_storage;
  trial_storage.state = current.layers;
  ae::Domain trial_domain{trial_storage};
  ae::DomainGraph trial_graph{&trial_domain, ae::GraphSerializationScope::NetworkShared};
  auto trial_held = trial_graph.LoadRoot(destination.obj_id);
  if (!trial_held || trial_held->GetClassId() != Document::kClassId ||
      !MergeEvents(*trial_held.as<Document>(), source, trial_storage, error)) return false;
  if (!MergeEvents(destination, source, storage, error)) return false;
  for (auto const& stamp : transfer.authors)
    destination.local_state->RememberStreamEvent(stamp);
  return true;
}
}  // namespace apptraverse::example::shared_editor
