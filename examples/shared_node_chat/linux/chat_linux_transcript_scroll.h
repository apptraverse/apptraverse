#pragma once

#include <algorithm>
#include <optional>
#include <utility>
#include "apptraverse/platform/linux/linux_fatal.h"
#include "apptraverse/platform/linux/linux_presentation_host.h"
#include "apptraverse/platform/linux/linux_ui_text_control_presenter.h"
#include "chat_controls.h"
#include "chat_ui_session.h"

namespace apptraverse::chat::gui {

// Bind the chat's LOCAL transcript position to the library's GtkTextView.
// Actual GTK adjustments stay on the presentation thread.
class LinuxTranscriptScroll {
 public:
  ~LinuxTranscriptScroll() { Detach(); }
  LinuxTranscriptScroll() = default;
  LinuxTranscriptScroll(LinuxTranscriptScroll const&) = delete;
  LinuxTranscriptScroll& operator=(LinuxTranscriptScroll const&) = delete;

  bool Apply(Session& session, ui::linux::LinuxPresentationHost& host) {
    FlushObservation();
    applying_ = true;
    bool const applied = session.ApplyPublication(&host);
    applying_ = false;
    if (!applied) return false;

    auto const& chat = *session.Mirror();
    auto* view = FindTranscript(chat);
    bool const remounted = view_ != view;
    if (remounted) {
      Detach();
      session_ = &session;
      view_ = view;
      adjustment_ = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
      g_object_add_weak_pointer(G_OBJECT(view_),
                                reinterpret_cast<gpointer*>(&view_));
      g_object_add_weak_pointer(G_OBJECT(adjustment_),
                                reinterpret_cast<gpointer*>(&adjustment_));
      g_signal_connect(adjustment_, "changed", G_CALLBACK(OnAdjustmentChanged),
                       this);
      g_signal_connect(adjustment_, "value-changed", G_CALLBACK(OnValueChanged),
                       this);
    }
    auto const published = chat.TranscriptScroll();
    if (pending_ == published) pending_.reset();
    auto const desired = pending_.value_or(published);
    if (remounted || ids_ != chat.message_ids || desired != anchor_) {
      ids_ = chat.message_ids;
      anchor_ = desired;
      QueueRestore();
    }
    return true;
  }

  void FlushObservation() {
    if (!observe_source_) return;
    g_source_remove(observe_source_);
    observe_source_ = 0;
    Observe();
  }

 private:
  static GtkWidget* FindTranscript(ChatUi const& chat) {
    using ui::linux::LinuxTextControlPresenter;
    for (auto const& presenter : chat.native_presenters) {
      if (presenter->GetClassId() != LinuxTextControlPresenter::kClassId)
        continue;
      auto const& text = static_cast<LinuxTextControlPresenter const&>(*presenter);
      if (text.control_id == kMessagesControl && GTK_IS_TEXT_VIEW(text.NativeWidget()))
        return text.NativeWidget();
    }
    FatalLinux("SharedNode Chat transcript presentation");
  }

  static void OnAdjustmentChanged(GtkAdjustment*, gpointer data) {
    static_cast<LinuxTranscriptScroll*>(data)->QueueRestore();
  }

  static void OnValueChanged(GtkAdjustment*, gpointer data) {
    auto& self = *static_cast<LinuxTranscriptScroll*>(data);
    if (self.applying_ || self.restore_source_ || self.observe_source_) return;
    self.observe_source_ = g_idle_add(
        [](gpointer p) -> gboolean {
          auto& state = *static_cast<LinuxTranscriptScroll*>(p);
          state.observe_source_ = 0;
          state.Observe();
          return G_SOURCE_REMOVE;
        },
        data);
  }

  void Observe() {
    if (!view_ || !adjustment_ || restore_source_) return;
    auto const* chat = session_->Mirror();
    if (!chat || ids_.empty()) return;
    auto const end = gtk_adjustment_get_upper(adjustment_) -
                     gtk_adjustment_get_page_size(adjustment_);
    TranscriptAnchor next;
    if (gtk_adjustment_get_value(adjustment_) < end - 1.0) {
      auto* view = GTK_TEXT_VIEW(view_);
      GdkRectangle visible{};
      gtk_text_view_get_visible_rect(view, &visible);
      GtkTextIter at{};
      gtk_text_view_get_iter_at_location(view, &at, visible.x, visible.y);
      gtk_text_view_backward_display_line_start(view, &at);
      auto offset = gtk_text_iter_get_offset(&at);
      for (std::size_t row{}; row < ids_.size(); ++row) {
        auto const& text = chat->connection.messages[row];
        auto const length = g_utf8_strlen(text.c_str(), text.size());
        if (offset <= length) {
          auto const* position = g_utf8_offset_to_pointer(text.c_str(), offset);
          next = {ids_[row], static_cast<std::uint32_t>(position - text.c_str())};
          break;
        }
        offset -= static_cast<int>(length + 1);
      }
      if (next.message_id.empty()) return;
    }
    if (next == anchor_) return;
    pending_ = anchor_ = next;
    session_->Proxy().Invoke(RootId(), &ChatUi::ObserveTranscriptScroll,
                             std::move(next));
  }

  void QueueRestore() {
    if (restore_source_) return;
    restore_source_ = g_idle_add(
        [](gpointer data) -> gboolean {
          auto& self = *static_cast<LinuxTranscriptScroll*>(data);
          self.restore_source_ = 0;
          self.Restore();
          return G_SOURCE_REMOVE;
        },
        this);
  }

  void Restore() {
    if (!view_ || !adjustment_) return;
    auto const* chat = session_->Mirror();
    if (!chat || ids_.empty()) return;
    auto value = gtk_adjustment_get_upper(adjustment_) -
                 gtk_adjustment_get_page_size(adjustment_);
    if (!anchor_.message_id.empty()) {
      auto position = chat->ResolveTranscriptScroll();
      if (pending_) {
        auto const it = std::find(ids_.begin(), ids_.end(), anchor_.message_id);
        if (it != ids_.end())
          position = TranscriptPosition{
              static_cast<std::size_t>(it - ids_.begin()),
              anchor_.text_byte_offset};
      }
      if (position) {
        auto const& rows = chat->connection.messages;
        auto const& row = rows[position->row];
        auto byte = std::min<std::size_t>(position->text_byte_offset, row.size());
        while (byte > 0 && byte < row.size() &&
               (static_cast<unsigned char>(row[byte]) & 0xc0) == 0x80)
          --byte;
        auto offset = g_utf8_strlen(row.data(), byte);
        for (std::size_t i{}; i < position->row; ++i)
          offset += g_utf8_strlen(rows[i].data(), rows[i].size()) + 1;
        auto* view = GTK_TEXT_VIEW(view_);
        GtkTextIter at{};
        gtk_text_buffer_get_iter_at_offset(gtk_text_view_get_buffer(view), &at,
                                           static_cast<int>(offset));
        GdkRectangle visible{}, location{};
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_location(view, &at, &location);
        value = gtk_adjustment_get_value(adjustment_) + location.y - visible.y;
      }
    }
    applying_ = true;
    gtk_adjustment_set_value(adjustment_, value);
    applying_ = false;
  }

  void Detach() {
    if (observe_source_) g_source_remove(observe_source_);
    if (restore_source_) g_source_remove(restore_source_);
    observe_source_ = restore_source_ = 0;
    if (adjustment_) {
      g_signal_handlers_disconnect_by_data(adjustment_, this);
      g_object_remove_weak_pointer(G_OBJECT(adjustment_),
                                   reinterpret_cast<gpointer*>(&adjustment_));
      adjustment_ = nullptr;
    }
    if (view_) {
      g_object_remove_weak_pointer(G_OBJECT(view_),
                                   reinterpret_cast<gpointer*>(&view_));
      view_ = nullptr;
    }
  }

  Session* session_{};
  GtkWidget* view_{};
  GtkAdjustment* adjustment_{};
  guint observe_source_{}, restore_source_{};
  bool applying_{};
  std::vector<std::string> ids_;
  TranscriptAnchor anchor_;
  std::optional<TranscriptAnchor> pending_;
};

}  // namespace apptraverse::chat::gui
