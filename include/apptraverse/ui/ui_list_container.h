#ifndef APPTRAVERSE_UI_UI_LIST_CONTAINER_H_
#define APPTRAVERSE_UI_UI_LIST_CONTAINER_H_

#include <string>
#include <vector>

#include "apptraverse/event_for.h"
#include "apptraverse/node_for.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/presenter.h"

#include "apptraverse/ui/ui_localization_string.h"
#include "apptraverse/ui/ui_push_button.h"

namespace apptraverse::ui {

class UiListRowPresenter;

class UiListRow : public NodeFor<UiListRow> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::ui::UiListRow", UiListRow, Node, 0)

 protected:
  UiListRow() = default;

 public:
  explicit UiListRow(ae::ObjProp prop) : NodeFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(primary_text), AE_MMBR(delete_button),
                    AE_MMBR(presenter))

  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, primary_text, delete_button, presenter);
  }

  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, primary_text, delete_button, presenter);
  }

  ae::ObjPtr<UiLocalizationString> primary_text;
  ae::ObjPtr<UiPushButton> delete_button;
  ae::ObjPtr<UiListRowPresenter> presenter;
};

class ReplaceUiListRowsEvent;
class RemoveUiListRowEvent;
class SetUiListSelectionEvent;

class UiListContainer : public NodeFor<UiListContainer> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::ui::UiListContainer", UiListContainer,
                           Node, 0)

 protected:
  UiListContainer() = default;

 public:
  explicit UiListContainer(ae::ObjProp prop) : NodeFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(rows), AE_MMBR(selection_index))

  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, rows, selection_index);
  }

  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, rows, selection_index);
  }

  std::vector<UiListRow::ptr> rows;
  std::int32_t selection_index;
  virtual std::int32_t PresentationSelectionIndex() const { return selection_index; }

  void Apply(ReplaceUiListRowsEvent const& event);
  void Apply(RemoveUiListRowEvent const& event);
  void Apply(SetUiListSelectionEvent const& event);

  // Indexed adapters for existing model/platform callers. Windows/headless
  // presenters enqueue the identity-based entry points below.
  void SubmitListRowActivatedFromUi(std::size_t row_index);
  void SubmitListRowSelectionChangedFromUi(std::size_t row_index);

  // Queued UI actions address the row identity. A removed row makes the action obsolete.
  void SubmitListRowActivatedById(ae::ObjId row_id);
  void SubmitListRowSelectionChangedById(ae::ObjId row_id);

  virtual void HandleListRowActivated(std::size_t row_index);
  virtual void HandleListRowSelectionChanged(std::size_t row_index);
};

// Visible list sync boundary: each row in container->rows for a presented list
// must resolve primary_text via Load() on the UI mirror (no ObjId recovery).
// Invalid link or unavailable mandatory label is fatal.
std::string ResolvePresentedListRowPrimaryText(UiListRow::ptr const& row,
                                               int language_index);

std::vector<std::string> ResolvePresentedListRowPrimaryTexts(
    UiListContainer const& container, int language_index);

// The model prepares the complete row graph before Commit. Replay adopts the
// same identities; Apply must never allocate replacement rows.
class ReplaceUiListRowsEvent
    : public EventFor<UiListContainer, ReplaceUiListRowsEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::ui::ReplaceUiListRowsEvent",
                           ReplaceUiListRowsEvent, Event, 0)
 protected:
  ReplaceUiListRowsEvent() = default;
 public:
  explicit ReplaceUiListRowsEvent(ae::ObjProp prop) : EventFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(rows), AE_MMBR(selection_index))

  std::vector<UiListRow::ptr> rows;
  std::int32_t selection_index;
};

class SetUiListSelectionEvent
    : public EventFor<UiListContainer, SetUiListSelectionEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::ui::SetUiListSelectionEvent",
                           SetUiListSelectionEvent, Event, 0)

 protected:
  SetUiListSelectionEvent() = default;

 public:
  explicit SetUiListSelectionEvent(ae::ObjProp prop) : EventFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(selection_index))

  std::int32_t selection_index;
};

class RemoveUiListRowEvent
    : public EventFor<UiListContainer, RemoveUiListRowEvent> {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::ui::RemoveUiListRowEvent",
                           RemoveUiListRowEvent, Event, 0)

 protected:
  RemoveUiListRowEvent() = default;

 public:
  explicit RemoveUiListRowEvent(ae::ObjProp prop) : EventFor{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(row_id))

  ae::ObjId row_id;
};

class UiListRowPresenter : public Presenter {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::ui::UiListRowPresenter",
                           UiListRowPresenter, Presenter, 0)

 protected:
  UiListRowPresenter() = default;

 public:
  explicit UiListRowPresenter(ae::ObjProp prop) : Presenter{prop} {}

  AE_OBJECT_REFLECT(AE_MMBR(row))

  template <typename Dnv>
  void Load(ae::Version<0>, Dnv& dnv) {
    dnv(base_, row);
  }

  template <typename Dnv>
  void Save(ae::Version<0>, Dnv& dnv) const {
    dnv(base_, row);
  }

  UiListRow::ptr row;
};

}  // namespace apptraverse::ui

#endif  // APPTRAVERSE_UI_UI_LIST_CONTAINER_H_
