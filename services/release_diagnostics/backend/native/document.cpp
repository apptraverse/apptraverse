#include "document.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_graph.h"
#include "apptraverse/shared_node.h"

namespace note {
namespace {
using namespace apptraverse;
class SetText;
class Document : public NodeFor<Document, SharedNode> {
  APPTRAVERSE_NAMED_OBJECT("simplenote::Document", Document, SharedNode, 0)
 protected:
  Document() = default;
 public:
  explicit Document(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(revision), AE_MMBR(text))
  template<class Dnv> void Load(ae::Version<0>, Dnv& dnv) { dnv(base_, revision, text); }
  template<class Dnv> void Save(ae::Version<0>, Dnv& dnv) const { dnv(base_, revision, text); }
  void Apply(SetText const& event);
  std::uint64_t revision{};
  std::string text;
};
class SetText : public EventFor<Document, SetText> {
  APPTRAVERSE_NAMED_OBJECT("simplenote::SetText", SetText, Event, 0)
 protected:
  SetText() = default;
 public:
  explicit SetText(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(text))
  template<class Dnv> void Load(ae::Version<0>, Dnv& dnv) { dnv(base_, text); }
  template<class Dnv> void Save(ae::Version<0>, Dnv& dnv) const { dnv(base_, text); }
  std::string text;
};
void Document::Apply(SetText const& event) { text = event.text; ++revision; }
APPTRAVERSE_REGISTER(Document);
APPTRAVERSE_REGISTER(SetText);

struct Graph {
  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  Document::ptr document;
  bool Load(Bytes const& bytes) {
    EnsureSharedNodeRegistration();
    SharedGraphSnapshot snapshot;
    ae::Ptr<ae::Obj> root;
    if (!DeserializeSharedGraph(bytes, snapshot) ||
        !ValidateSharedGraphSnapshot(snapshot, Document::kClassId) ||
        !ImportSharedGraphNewObjects(snapshot, domain, storage, root)) return false;
    document = Document::ptr{&domain, snapshot.root_id, {}, root};
    return document.is_valid() && document.is_loaded();
  }
};
}
bool DecodeDocument(Bytes const& bytes, DocumentValue& out) {
  if (bytes.empty()) { out = {}; return true; }
  Graph graph;
  if (!graph.Load(bytes)) return false;
  out = {graph.document->revision, graph.document->text};
  return true;
}
bool UpdateDocument(Bytes const& previous, std::string const& text, Bytes& next) {
  Graph graph;
  if (previous.empty()) {
    EnsureSharedNodeRegistration();
    graph.document = Document::ptr::Create(ae::CreateWith{graph.domain});
    InitializeRuntimeNode(*graph.document);
  } else if (!graph.Load(previous)) return false;
  // The storage service is the only author. Consumers receive materialized
  // snapshots; no device holds a cursor into this server-side journal.
  graph.document->SetJournalCompactionBlocked(false);
  graph.document->SetImmediateEventCompaction(true);
  if (text != graph.document->text) {
    auto event = SetText::ptr::Create(ae::CreateWith{graph.domain});
    event->text = text;
    graph.document->Commit(event);
  }
  return SerializeSharedGraph(*graph.document, next);
}
}
