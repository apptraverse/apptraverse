#include "editor_model.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <map>
#include <utility>

#include "apptraverse/runtime_node.h"
#include "apptraverse/shared_sync.h"

namespace apptraverse::example::shared_editor {
namespace {
struct IdLess {
  bool operator()(AtomId const& a, AtomId const& b) const {
    if (a.operation != b.operation) return a.operation < b.operation;
    return a.offset < b.offset;
  }
};

bool IsRoot(AtomId const& id) {
  return id.operation == ae::ObjId{} && id.offset == 0;
}
bool ValidId(AtomId const& id) { return id.operation != ae::ObjId{}; }
bool ValidScalar(std::uint32_t c) {
  return c <= 0x10ffff && !(c >= 0xd800 && c <= 0xdfff);
}

bool DecodeUtf8(std::string const& text, std::vector<std::uint32_t>& result) {
  for (std::size_t i = 0; i < text.size();) {
    auto const first = static_cast<unsigned char>(text[i++]);
    std::uint32_t value;
    unsigned continuation;
    std::uint32_t minimum;
    if (first < 0x80) { value = first; continuation = 0; minimum = 0; }
    else if (first >= 0xc2 && first <= 0xdf) {
      value = first & 0x1f; continuation = 1; minimum = 0x80;
    } else if (first >= 0xe0 && first <= 0xef) {
      value = first & 0x0f; continuation = 2; minimum = 0x800;
    } else if (first >= 0xf0 && first <= 0xf4) {
      value = first & 7; continuation = 3; minimum = 0x10000;
    } else { return false; }
    if (continuation > text.size() - i) return false;
    for (unsigned n = 0; n < continuation; ++n) {
      auto const next = static_cast<unsigned char>(text[i++]);
      if ((next & 0xc0) != 0x80) return false;
      value = (value << 6) | (next & 0x3f);
    }
    if (value < minimum || !ValidScalar(value)) return false;
    result.push_back(value);
  }
  return true;
}

void EncodeScalar(std::uint32_t c, std::string& text) {
  if (c < 0x80) text.push_back(static_cast<char>(c));
  else if (c < 0x800) {
    text.push_back(static_cast<char>(0xc0 | (c >> 6)));
    text.push_back(static_cast<char>(0x80 | (c & 0x3f)));
  } else if (c < 0x10000) {
    text.push_back(static_cast<char>(0xe0 | (c >> 12)));
    text.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
    text.push_back(static_cast<char>(0x80 | (c & 0x3f)));
  } else {
    text.push_back(static_cast<char>(0xf0 | (c >> 18)));
    text.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3f)));
    text.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
    text.push_back(static_cast<char>(0x80 | (c & 0x3f)));
  }
}

std::vector<Atom const*> OrderedAtoms(Document const& document) {
  std::map<AtomId, std::vector<Atom const*>, IdLess> children;
  for (auto const& atom : document.atoms) children[atom.after].push_back(&atom);
  for (auto& [parent, siblings] : children) {
    std::sort(siblings.begin(), siblings.end(), [](auto a, auto b) {
      if (a->lamport != b->lamport) return a->lamport > b->lamport;
      return IdLess{}(b->id, a->id);
    });
  }
  std::vector<Atom const*> result, stack;
  auto push_children = [&](AtomId const& parent) {
    auto found = children.find(parent);
    if (found != children.end())
      for (auto it = found->second.rbegin(); it != found->second.rend(); ++it)
        stack.push_back(*it);
  };
  push_children({});
  while (!stack.empty()) {
    auto const* atom = stack.back();
    stack.pop_back();
    result.push_back(atom);
    // A deleted predecessor remains an anchor. Missing predecessors leave a
    // disconnected run invisible until its insertion arrives, without repair.
    push_children(atom->id);
  }
  return result;
}

bool IsVisible(Document const& document, Atom const& atom) {
  return document.EditEnabled(atom.id.operation) &&
      !std::binary_search(document.tombstones.begin(),
                          document.tombstones.end(), atom.id, IdLess{});
}

std::vector<Atom const*> VisibleAtoms(Document const& document) {
  auto ordered = OrderedAtoms(document);
  ordered.erase(std::remove_if(ordered.begin(), ordered.end(),
      [&](Atom const* atom) { return !IsVisible(document, *atom); }), ordered.end());
  return ordered;
}

void RefreshTombstones(Document& document) {
  document.tombstones.clear();
  for (auto const& edit : document.edits) {
    if (!document.EditEnabled(edit.id)) continue;
    document.tombstones.insert(document.tombstones.end(), edit.erased.begin(),
                               edit.erased.end());
  }
  std::sort(document.tombstones.begin(), document.tombstones.end(), IdLess{});
  document.tombstones.erase(
      std::unique(document.tombstones.begin(), document.tombstones.end()),
      document.tombstones.end());
}
}  // namespace

bool DecodeTextUtf8(std::string const& text,
                     std::vector<std::uint32_t>& scalars) {
  std::vector<std::uint32_t> decoded;
  if (!DecodeUtf8(text, decoded)) return false;
  scalars = std::move(decoded);
  return true;
}

std::string Document::TextUtf8() const {
  std::string text;
  for (auto atom : VisibleAtoms(*this)) EncodeScalar(atom->scalar, text);
  return text;
}

std::vector<AtomId> Document::VisibleIds() const {
  std::vector<AtomId> ids;
  for (auto atom : VisibleAtoms(*this)) ids.push_back(atom->id);
  return ids;
}

bool Document::PrepareReplace(ReplaceEvent& event, std::size_t start,
                              std::size_t count, std::string const& utf8,
                              std::string author_uid) const {
  auto const visible = VisibleIds();
  std::vector<std::uint32_t> inserted;
  if (start > visible.size() || count > visible.size() - start ||
      !DecodeUtf8(utf8, inserted) ||
      inserted.size() > std::numeric_limits<std::uint32_t>::max() ||
      (count == 0 && inserted.empty()) ||
      max_lamport == std::numeric_limits<std::uint64_t>::max() ||
      event.obj_id == ae::ObjId{}) return false;
  event.anchor = start == 0 ? AtomId{} : visible[start - 1];
  event.erased.assign(visible.begin() + start, visible.begin() + start + count);
  event.inserted = std::move(inserted);
  event.lamport = max_lamport + 1;
  event.author_uid = std::move(author_uid);
  return true;
}

bool Document::EditEnabled(ae::ObjId id) const {
  auto edit = std::lower_bound(edits.begin(), edits.end(), id,
      [](EditRecord const& a, ae::ObjId b) { return a.id < b; });
  if (edit == edits.end() || edit->id != id) return false;
  EditToggle const* latest = nullptr;
  for (auto const& toggle : toggles) {
    if (toggle.target != id || toggle.author_uid != edit->author_uid) continue;
    if (!latest || toggle.lamport > latest->lamport ||
        (toggle.lamport == latest->lamport && latest->id < toggle.id))
      latest = &toggle;
  }
  return !latest || latest->enabled;
}

std::vector<ae::ObjId> Document::OwnEdits(std::string const& author_uid) const {
  std::vector<EditRecord const*> owned;
  for (auto const& edit : edits)
    if (edit.author_uid == author_uid) owned.push_back(&edit);
  std::sort(owned.begin(), owned.end(), [](auto a, auto b) {
    if (a->lamport != b->lamport) return a->lamport < b->lamport;
    return a->id < b->id;
  });
  std::vector<ae::ObjId> ids;
  for (auto edit : owned) ids.push_back(edit->id);
  return ids;
}

bool Document::PrepareSetEditEnabled(SetEditEnabledEvent& event, ae::ObjId id,
                                     std::string author_uid, bool enabled) const {
  auto edit = std::lower_bound(edits.begin(), edits.end(), id,
      [](EditRecord const& a, ae::ObjId b) { return a.id < b; });
  if (edit == edits.end() || edit->id != id || author_uid.empty() ||
      edit->author_uid != author_uid || EditEnabled(id) == enabled ||
      max_lamport == std::numeric_limits<std::uint64_t>::max() ||
      event.obj_id == ae::ObjId{} || event.obj_id == id) return false;
  event.target = id;
  event.author_uid = std::move(author_uid);
  event.enabled = enabled;
  event.lamport = max_lamport + 1;
  return true;
}

std::optional<CaretAnchor> Document::MakeCaret(std::size_t position) const {
  auto visible = VisibleIds();
  if (position > visible.size()) return std::nullopt;
  return CaretAnchor{position == 0 ? AtomId{} : visible[position - 1]};
}

std::optional<std::size_t> Document::ResolveCaret(CaretAnchor const& caret) const {
  if (IsRoot(caret.predecessor)) return 0;
  std::size_t position = 0;
  for (auto atom : OrderedAtoms(*this)) {
    if (IsVisible(*this, *atom)) ++position;
    if (atom->id == caret.predecessor) return position;
  }
  return std::nullopt;
}

bool Document::CanApply(ReplaceEvent const& event) const {
  if (event.obj_id == ae::ObjId{} || event.lamport == 0 ||
      (!IsRoot(event.anchor) && !ValidId(event.anchor)) ||
      event.anchor.operation == event.obj_id ||
      (event.erased.empty() && event.inserted.empty()) ||
      event.inserted.size() > std::numeric_limits<std::uint32_t>::max())
    return false;
  for (auto id : event.erased)
    if (!ValidId(id) || id.operation == event.obj_id) return false;
  for (auto scalar : event.inserted) if (!ValidScalar(scalar)) return false;
  return true;
}

bool Document::CanApply(SetEditEnabledEvent const& event) const {
  // Ownership is checked when materializing against the immutable edit record,
  // rather than requiring arrival of that record before an out-of-order toggle.
  return event.obj_id != ae::ObjId{} && event.target != ae::ObjId{} &&
      event.obj_id != event.target && !event.author_uid.empty() &&
      event.lamport != 0;
}

bool Document::CanApply(AdmitEditorPeerEvent const& event) const {
  return event.link.is_valid() && event.link.is_loaded() &&
      !event.link->endpoint_uid.empty() && !event.name.empty() &&
      std::none_of(links.begin(), links.end(), [&](auto const& link) {
        return link->endpoint_uid == event.link->endpoint_uid;
      });
}

void Document::Apply(ReplaceEvent const& event) {
  if (before_apply) before_apply(*this, event);
  auto edit = std::lower_bound(edits.begin(), edits.end(), event.obj_id,
      [](EditRecord const& a, ae::ObjId b) { return a.id < b; });
  if (edit == edits.end() || edit->id != event.obj_id)
    edits.insert(edit, EditRecord{event.obj_id, event.author_uid, event.lamport,
                                  event.erased});
  AtomId after = event.anchor;
  for (std::size_t i = 0; i < event.inserted.size(); ++i) {
    Atom atom{{event.obj_id, static_cast<std::uint32_t>(i)}, after,
               event.lamport, event.inserted[i]};
    auto found = std::lower_bound(atoms.begin(), atoms.end(), atom.id,
        [](Atom const& a, AtomId const& id) { return IdLess{}(a.id, id); });
    if (found == atoms.end() || found->id != atom.id) atoms.insert(found, atom);
    after = atom.id;
  }
  RefreshTombstones(*this);
  max_lamport = std::max(max_lamport, event.lamport);
  NoteMaterializedChange();
}

void Document::Apply(SetEditEnabledEvent const& event) {
  if (before_apply) before_apply(*this, event);
  auto found = std::lower_bound(toggles.begin(), toggles.end(), event.obj_id,
      [](EditToggle const& a, ae::ObjId b) { return a.id < b; });
  if (found == toggles.end() || found->id != event.obj_id)
    toggles.insert(found, EditToggle{event.obj_id, event.target, event.author_uid,
                                    event.lamport, event.enabled});
  RefreshTombstones(*this);
  max_lamport = std::max(max_lamport, event.lamport);
  NoteMaterializedChange();
}

void Document::Apply(AdmitEditorPeerEvent const& event) {
  if (before_apply) before_apply(*this, event);
  links.push_back(event.link);
  members.push_back({event.link->endpoint_uid, event.name});
  std::sort(links.begin(), links.end(), [](auto const& a, auto const& b) {
    return a->endpoint_uid < b->endpoint_uid;
  });
  std::sort(members.begin(), members.end(), [](auto const& a, auto const& b) {
    return a.uid < b.uid;
  });
  NoteMaterializedChange();
}

APPTRAVERSE_REGISTER(Document);
[[noreturn]] void Document::Apply(CrashDocumentEvent const& event) {
  if (before_apply) before_apply(*this, event);
  std::abort();
}

APPTRAVERSE_REGISTER(CrashDocumentEvent);
APPTRAVERSE_REGISTER(ReplaceEvent);
APPTRAVERSE_REGISTER(SetEditEnabledEvent);
APPTRAVERSE_REGISTER(AdmitEditorPeerEvent);

void EnsureEditorRegistration() { EnsureSharedNodeRegistration(); }

Document::ptr CreateDocument(ae::Domain& domain,
                              std::vector<SharedLinkDescriptor::ptr> links,
                              std::string host_uid, std::string host_name) {
  EnsureEditorRegistration();
  auto document = Document::ptr::Create(ae::CreateWith{domain});
  document->SetObjectScope({document.id(), {}, false});
  document->atoms.clear();
  document->tombstones.clear();
  document->max_lamport = 0;
  document->edits.clear();
  document->toggles.clear();
  document->host_uid = std::move(host_uid);
  if (document->host_uid.empty() && !links.empty())
    document->host_uid = links.front()->endpoint_uid;
  document->members.clear();
  if (!document->host_uid.empty())
    document->members.push_back({document->host_uid,
        host_name.empty() ? document->host_uid : std::move(host_name)});
  document->links = std::move(links);
  SharedSyncRuntime::InitializeLocalState(*document);
  InitializeRuntimeNode(*document);
  return document;
}

}  // namespace apptraverse::example::shared_editor
