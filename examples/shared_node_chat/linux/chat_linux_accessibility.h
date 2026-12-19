#pragma once

#include "apptraverse/platform/linux/linux_fatal.h"
#include "apptraverse/platform/linux/linux_ui_list_presenter.h"
#include "chat_controls.h"
#include "chat_ui_model.h"

namespace apptraverse::chat::gui {

inline void ApplyLinuxAccessibility(ChatUi const& model) {
  using ui::linux::LinuxListContainerPresenter;
  for (auto const& presenter : model.native.presenters) {
    if (presenter->GetClassId() == LinuxListContainerPresenter::kClassId) {
      auto const& list =
          static_cast<LinuxListContainerPresenter const&>(*presenter);
      if (list.control_id != kParticipantsControl) continue;
      auto* accessible = gtk_widget_get_accessible(list.ListWidget());
      auto const label = model.Text(Label::People);
      auto const* current = atk_object_get_name(accessible);
      if (!current || label != current)
        atk_object_set_name(accessible, label.c_str());
      return;
    }
  }
  FatalLinux("SharedNode Chat participants presentation");
}

}  // namespace apptraverse::chat::gui
