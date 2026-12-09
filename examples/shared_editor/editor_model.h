#ifndef APPTRAVERSE_EXAMPLE_SHARED_EDITOR_MODEL_H_
#define APPTRAVERSE_EXAMPLE_SHARED_EDITOR_MODEL_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "apptraverse/shared_node.h"

namespace apptraverse::example::shared_editor {

// The editing unit is one Unicode scalar value, not a UTF-8 byte, UTF-16 code
// unit or grapheme cluster. IDs survive replay, snapshots and native storage.
// An empty operation and offset zero denote the document's permanent root.
struct AtomId {
  ae::ObjId operation;
  std::uint32_t offset{0};
  AE_REFLECT_MEMBERS(operation, offset)
  bool operator==(AtomId const&) const = default;
};

struct Atom {
  AtomId id;
  AtomId after;
  std::uint64_t lamport{0};
  std::uint32_t scalar{0};
  AE_REFLECT_MEMBERS(id, after, lamport, scalar)
  bool operator==(Atom const&) const = default;
};

struct EditRecord {
  ae::ObjId id;
  std::string author_uid;
  std::uint64_t lamport{0};
  std::vector<AtomId> erased;
  AE_REFLECT_MEMBERS(id, author_uid, lamport, erased)
  bool operator==(EditRecord const&) const = default;
};

struct EditToggle {
  ae::ObjId id;
  ae::ObjId target;
  std::string author_uid;
  std::uint64_t lamport{0};
  bool enabled{true};
  AE_REFLECT_MEMBERS(id, target, author_uid, lamport, enabled)
  bool operator==(EditToggle const&) const = default;
};

// Carets/presence are runtime messages, separate from the text journal. The
// anchor is a durable scalar predecessor, including a deleted predecessor.
struct CaretAnchor {
  AtomId predecessor;
  AE_REFLECT_MEMBERS(predecessor)
  bool operator==(CaretAnchor const&) const = default;
};

struct MemberRecord {
  std::string uid;
  std::string name;
  AE_REFLECT_MEMBERS(uid, name)
  bool operator==(MemberRecord const&) const = default;
};

class ReplaceEvent;
class SetEditEnabledEvent;
class AdmitEditorPeerEvent;
class CrashDocumentEvent;
class Document : public NodeFor<Document, SharedNode> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::Document",
                           Document, SharedNode, 0)
 protected:
  Document() = default;

 public:
  explicit Document(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(atoms), AE_MMBR(tombstones), AE_MMBR(max_lamport),
                    AE_MMBR(edits), AE_MMBR(toggles), AE_MMBR(host_uid),
                    AE_MMBR(members))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, atoms, tombstones, max_lamport, edits, toggles, host_uid, members);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, atoms, tombstones, max_lamport, edits, toggles, host_uid, members);
  }

  std::string TextUtf8() const;
  std::vector<AtomId> VisibleIds() const;
  // Resolve the caller's current scalar range into stable IDs before commit.
  // On invalid UTF-8/ranges, no-op or Lamport exhaustion, return false without
  // modifying the event. Submit the prepared event through SharedSyncRuntime.
  bool PrepareReplace(ReplaceEvent& event, std::size_t start, std::size_t count,
                      std::string const& utf8, std::string author_uid = {}) const;
  bool PrepareSetEditEnabled(SetEditEnabledEvent& event, ae::ObjId edit,
                             std::string author_uid, bool enabled) const;
  bool EditEnabled(ae::ObjId edit) const;
  std::vector<ae::ObjId> OwnEdits(std::string const& author_uid) const;
  std::optional<CaretAnchor> MakeCaret(std::size_t scalar_position) const;
  std::optional<std::size_t> ResolveCaret(CaretAnchor const& caret) const;
  bool CanApply(ReplaceEvent const& event) const;
  bool CanApply(SetEditEnabledEvent const& event) const;
  bool CanApply(AdmitEditorPeerEvent const& event) const;
  void Apply(ReplaceEvent const& event);
  void Apply(SetEditEnabledEvent const& event);
  void Apply(AdmitEditorPeerEvent const& event);
  // Runtime capability: never serialized or shared. Only an explicit local
  // diagnostic command/replay arms the following immediate native Commit.
  std::function<void(Document const&, Event const&)> before_apply;
  void ArmLocalCrashForDiagnostics() { local_crash_armed_ = true; }
  bool CanApply(CrashDocumentEvent const&) const { return local_crash_armed_; }
  [[noreturn]] void Apply(CrashDocumentEvent const&);
  bool ReplayDiagnosticEvent(Event const& event) {
    if (event.TargetClassId() != kClassId || !event.CanApplyTo(*this)) return false;
    ApplyEvent(event); return true;
  }

  // Canonical ID order makes materialized state independent of arrival order.
  // Tombstones, including currently unknown IDs, are deliberately retained.
  std::vector<Atom> atoms;
  std::vector<AtomId> tombstones;
  std::uint64_t max_lamport{0};
  std::vector<EditRecord> edits;
  std::vector<EditToggle> toggles;
  std::string host_uid;
  std::vector<MemberRecord> members;
 private:
  bool local_crash_armed_{};
};

// Deliberate local diagnostic ingress, not a collaborative editing operation.
// Unarmed ordinary network/replay validation rejects this native Event.
class CrashDocumentEvent : public EventFor<Document, CrashDocumentEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::CrashDocumentEvent",
                          CrashDocumentEvent, Event, 0)
 protected: CrashDocumentEvent() = default;
 public:
  explicit CrashDocumentEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT()
  template<class D> void Load(ae::Version<0>, D& d) { d(base_); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_); }
};

// Replacement is one native, serializable Event: delete precisely the observed
// IDs and insert a chained run after the observed predecessor. Concurrent text
// absent from erased is retained. No position is interpreted during replay.
class ReplaceEvent : public EventFor<Document, ReplaceEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::ReplaceEvent",
                           ReplaceEvent, Event, 0)
 protected:
  ReplaceEvent() = default;

 public:
  explicit ReplaceEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(anchor), AE_MMBR(erased), AE_MMBR(inserted),
                    AE_MMBR(lamport), AE_MMBR(author_uid))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, anchor, erased, inserted, lamport, author_uid);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, anchor, erased, inserted, lamport, author_uid);
  }
  AtomId anchor;
  std::vector<AtomId> erased;
  std::vector<std::uint32_t> inserted;
  std::uint64_t lamport{0};
  std::string author_uid;
};

// Selective undo/redo changes only one author's edit. Disabling an insertion
// leaves its anchors available for other authors' descendants. Deletion owners
// are independent, so undoing one delete cannot undo a different author's delete.
// Session/transport code binds author_uid to its submitting endpoint identity.
class SetEditEnabledEvent : public EventFor<Document, SetEditEnabledEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::shared_editor::SetEditEnabledEvent",
      SetEditEnabledEvent, Event, 0)
 protected:
  SetEditEnabledEvent() = default;
 public:
  explicit SetEditEnabledEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(target), AE_MMBR(author_uid), AE_MMBR(enabled),
                    AE_MMBR(lamport))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) {
    d(base_, target, author_uid, enabled, lamport);
  }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const {
    d(base_, target, author_uid, enabled, lamport);
  }
  ae::ObjId target;
  std::string author_uid;
  bool enabled{true};
  std::uint64_t lamport{0};
};

class AdmitEditorPeerEvent : public EventFor<Document, AdmitEditorPeerEvent> {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::shared_editor::AdmitEditorPeerEvent",
      AdmitEditorPeerEvent, Event, 0)
 protected:
  AdmitEditorPeerEvent() = default;
 public:
  explicit AdmitEditorPeerEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(link), AE_MMBR(name))
  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& d) { d(base_, link, name); }
  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& d) const { d(base_, link, name); }
  SharedLinkDescriptor::ptr link;
  std::string name;
};

// All-or-nothing strict decoding, shared by the session's observed-text diff.
bool DecodeTextUtf8(std::string const& text, std::vector<std::uint32_t>& scalars);
void EnsureEditorRegistration();
Document::ptr CreateDocument(
    ae::Domain& domain, std::vector<SharedLinkDescriptor::ptr> links = {},
    std::string host_uid = {}, std::string host_name = {});

}  // namespace apptraverse::example::shared_editor
#endif
