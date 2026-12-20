#include "native_view.h"
#include "session.h"

#include "apptraverse/platform/linux/linux_ui_client_mount.h"

#include <gtk/gtk.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace update_lab {
namespace {
using Slot = ControlSlot;
using apptraverse::ui::UiLayoutMeasurement;
using apptraverse::ui::linux::CreateClientMount;
using apptraverse::ui::linux::SetClientMountChildFrameIfChanged;
using apptraverse::ui::linux::SetNativeSizeRequestIfChanged;

void AccessibleName(GtkWidget* widget, std::string const& name) {
  auto accessible = gtk_widget_get_accessible(widget);
  auto previous = atk_object_get_name(accessible);
  if (!previous || name != previous) atk_object_set_name(accessible, name.c_str());
}

void SetLabel(GtkWidget* widget, std::string const& text) {
  if (text != gtk_label_get_text(GTK_LABEL(widget)))
    gtk_label_set_text(GTK_LABEL(widget), text.c_str());
}

void SetButton(GtkWidget* widget, std::string const& text) {
  auto label = gtk_button_get_label(GTK_BUTTON(widget));
  if (!label || text != label) gtk_button_set_label(GTK_BUTTON(widget), text.c_str());
}

struct List {
  GtkWidget* widget{};
  std::vector<std::string> labels;

  void Update(std::vector<std::string> next, int selected = -1) {
    auto list = GTK_LIST_BOX(widget);
    // Retain native rows and their keyboard focus across progress publications.
    if (next != labels) {
      for (std::size_t n = 0; n < next.size(); ++n) {
        auto row = gtk_list_box_get_row_at_index(list, static_cast<int>(n));
        if (!row) {
          auto label = gtk_label_new("");
          gtk_label_set_xalign(GTK_LABEL(label), 0);
          gtk_container_add(GTK_CONTAINER(list), label);
          row = gtk_list_box_get_row_at_index(list, static_cast<int>(n));
          if (gtk_list_box_get_selection_mode(list) == GTK_SELECTION_NONE) {
            gtk_list_box_row_set_activatable(row, FALSE);
            gtk_widget_set_can_focus(GTK_WIDGET(row), FALSE);
          }
          gtk_widget_show_all(GTK_WIDGET(row));
        }
        SetLabel(gtk_bin_get_child(GTK_BIN(row)), next[n]);
        AccessibleName(GTK_WIDGET(row), next[n]);
      }
      while (auto row = gtk_list_box_get_row_at_index(list, static_cast<int>(next.size())))
        gtk_widget_destroy(GTK_WIDGET(row));
      labels = std::move(next);
    }
    if (gtk_list_box_get_selection_mode(list) != GTK_SELECTION_NONE) {
      auto row = selected < 0 ? nullptr : gtk_list_box_get_row_at_index(list, selected);
      if (row != gtk_list_box_get_selected_row(list)) gtk_list_box_select_row(list, row);
    }
  }
};

class Window {
 public:
  explicit Window(Options const& value) : options{value} {}

  void Create();
  void Render();

  Options const& options;
  apptraverse::ApplicationModelRuntime runtime;
  apptraverse::ModelObjectProxy proxy{[this](auto work) { runtime.Post(std::move(work)); }};
  GtkWidget* window{};
  int result{1};
  bool closing{false};

 private:
  bool Lifecycle() const { return !options.app.empty(); }
  ViewData const& Data() const { return static_cast<LabView&>(ui->root()).data; }
  GtkWidget* Get(Slot slot) const { return controls[static_cast<std::size_t>(slot)]; }
  void Send(Command command) { proxy.Invoke(kViewId, &LabView::Submit, std::move(command)); }
  void QueueLayout();
  bool Layout();
  void Put(Slot, GtkWidget*);
  void Label(Slot, bool wrap = false);
  void AddList(Slot, List&, GtkSelectionMode);
  void Action(Slot, char const*);
  void UpdateImage(Slot, std::string const&, std::string&);
  void RenderSmoke(LabView const&, DownloadDisplay const&);
  void FileDialog(bool save_file);
  void SaveNote() { Send({"note", gtk_entry_get_text(GTK_ENTRY(Get(Slot::Note))), 0, 0, 0, 0}); }

  GtkWidget *scroller{}, *viewport{}, *mount{};
  std::unique_ptr<apptraverse::ApplicationUiSession> ui;
  std::array<GtkWidget*, static_cast<std::size_t>(Slot::TextureQuality) + 1> controls{};
  List languages, releases, clones;
  bool initialized{false}, rendering{false};
  guint layout_idle{};
  enum class Smoke { Initial, Downloading, Paused, SavingDraft, Resuming } smoke{Smoke::Initial};
  GtkListBoxRow* smoke_active_row{};
  std::size_t smoke_clone_count{};
  std::string artwork_path, localized_artwork_path, published_note, smoke_draft;
};

void Window::Put(Slot slot, GtkWidget* widget) {
  controls[static_cast<std::size_t>(slot)] = widget;
  gtk_fixed_put(GTK_FIXED(mount), widget, 0, 0);
}

void Window::Label(Slot slot, bool wrap) {
  auto widget = gtk_label_new("");
  gtk_label_set_xalign(GTK_LABEL(widget), 0);
  gtk_label_set_line_wrap(GTK_LABEL(widget), wrap);
  if (wrap) gtk_label_set_line_wrap_mode(GTK_LABEL(widget), PANGO_WRAP_WORD_CHAR);
  Put(slot, widget);
}

void Window::AddList(Slot slot, List& list, GtkSelectionMode selection) {
  auto container = gtk_scrolled_window_new(nullptr, nullptr);
  gtk_widget_set_can_focus(container, FALSE);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(container), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(container), GTK_SHADOW_IN);
  list.widget = gtk_list_box_new();
  gtk_list_box_set_selection_mode(GTK_LIST_BOX(list.widget), selection);
  gtk_container_add(GTK_CONTAINER(container), list.widget);
  Put(slot, container);
}

void Window::Action(Slot slot, char const* operation) {
  auto button = gtk_button_new();
  g_object_set_data(G_OBJECT(button), "update-lab-action", const_cast<char*>(operation));
  g_signal_connect(button, "clicked", G_CALLBACK(+[](GtkButton* control, gpointer pointer) {
    auto& self = *static_cast<Window*>(pointer);
    auto action = static_cast<char const*>(g_object_get_data(G_OBJECT(control), "update-lab-action"));
    self.Send({action, "", 0, 0, 0, 0});
  }), this);
  Put(slot, button);
}

void Window::QueueLayout() {
  if (closing || layout_idle) return;
  layout_idle = g_idle_add(+[](gpointer pointer) -> gboolean {
    auto& self = *static_cast<Window*>(pointer);
    self.layout_idle = 0;
    if (self.Layout() && self.ui)
      AcknowledgeHealth(self.options, static_cast<LabView const&>(self.ui->root()));
    return G_SOURCE_REMOVE;
  }, this);
}

bool Window::Layout() {
  // Read the viewport after GTK completes the current native resize.
  GtkAllocation allocation{};
  gtk_widget_get_allocation(viewport, &allocation);
  if (!ui || allocation.width <= 1 || allocation.height <= 1) return false;
  auto const& layout = static_cast<LabView const&>(ui->root()).layout;
  // GTK allocations and Pango measurements use logical units, even on HiDPI displays.
  std::vector<UiLayoutMeasurement> measurements;
  for (std::uint32_t id = 1; id < controls.size(); ++id) {
    measurements.push_back({id});
    auto widget = controls[id];
    if (!widget || !gtk_widget_get_visible(widget)) continue;
    bool button = GTK_IS_BUTTON(widget);
    if (!button && !GTK_IS_LABEL(widget)) continue;
    auto text = button ? gtk_button_get_label(GTK_BUTTON(widget)) : gtk_label_get_text(GTK_LABEL(widget));
    auto pango = gtk_widget_create_pango_layout(widget, text ? text : "");
    int width{}, height{};
    pango_layout_get_pixel_size(pango, &width, &height);
    int min_width = width;
    if (!button && gtk_label_get_line_wrap(GTK_LABEL(widget))) {
      pango_layout_set_wrap(pango, PANGO_WRAP_WORD_CHAR);
      pango_layout_set_width(pango, PANGO_SCALE);
      pango_layout_get_pixel_size(pango, &min_width, nullptr);
    }
    g_object_unref(pango);
    auto style = gtk_widget_get_style_context(widget);
    auto state = gtk_style_context_get_state(style);
    GtkBorder padding{}, border{};
    gtk_style_context_get_padding(style, state, &padding);
    gtk_style_context_get_border(style, state, &border);
    auto horizontal = padding.left + padding.right + border.left + border.right;
    auto vertical = padding.top + padding.bottom + border.top + border.bottom;
    if (GTK_IS_CHECK_BUTTON(widget)) horizontal += 24;
    measurements.back() = {id, static_cast<double>(min_width + horizontal),
                           static_cast<double>(height + vertical),
                           static_cast<double>(width + horizontal),
                           static_cast<double>(height + vertical)};
  }
  auto remeasure = [&](std::uint32_t id, double width) {
    auto widget = controls[id];
    auto measured = measurements[id - 1];
    if (!GTK_IS_LABEL(widget) || !gtk_label_get_line_wrap(GTK_LABEL(widget))) return measured;
    auto pango = gtk_widget_create_pango_layout(widget, gtk_label_get_text(GTK_LABEL(widget)));
    pango_layout_set_wrap(pango, PANGO_WRAP_WORD_CHAR);
    pango_layout_set_width(pango, static_cast<int>(width * PANGO_SCALE));
    int height{};
    pango_layout_get_pixel_size(pango, nullptr, &height);
    g_object_unref(pango);
    measured.min_height = std::max(measured.min_height, static_cast<double>(height));
    measured.preferred_height = std::max(measured.preferred_height, measured.min_height);
    return measured;
  };
  auto solved = apptraverse::ui::ComputeUiConstraintLayout(layout, allocation.width, allocation.height,
                                                            measurements, remeasure);
  if (!solved.valid) Fail(solved.error);
  SetNativeSizeRequestIfChanged(mount, static_cast<int>(std::ceil(solved.content_width)),
                                static_cast<int>(std::ceil(solved.content_height)));
  for (auto const& rect : solved.controls) {
    SetClientMountChildFrameIfChanged(controls[rect.control_id],
        static_cast<int>(std::lround(rect.x)), static_cast<int>(std::lround(rect.y)),
        std::max(1, static_cast<int>(std::lround(rect.width))),
        std::max(1, static_cast<int>(std::lround(rect.height))));
  }
  return true;
}

void Window::UpdateImage(Slot slot, std::string const& path, std::string& previous) {
  if (path == previous) return;
  auto widget = Get(slot);
  if (path.empty()) {
    gtk_image_clear(GTK_IMAGE(widget));
  } else {
    GError* error = nullptr;
    auto pixels = gdk_pixbuf_new_from_file_at_scale(path.c_str(), 240, 88, TRUE, &error);
    if (!pixels) {
      if (error) g_error_free(error);
      Fail("prepared native bitmap could not be loaded");
    }
    gtk_image_set_from_pixbuf(GTK_IMAGE(widget), pixels);
    g_object_unref(pixels);
  }
  gtk_widget_set_visible(widget, !path.empty());
  previous = path;
}

void Window::Render() {
  auto bytes = runtime.TakePublishedCopyForUiApply();
  if (bytes.empty()) return;
  if (!ui) ui = std::make_unique<apptraverse::ApplicationUiSession>(bytes, nullptr, proxy, nullptr, false);
  else ui->ApplyStructural(bytes);
  runtime.NotifyPublicationConsumed();

  auto const& view = static_cast<LabView&>(ui->root());
  auto const& data = view.data;
  if (!initialized) {
    initialized = true;
    gtk_window_move(GTK_WINDOW(window), data.x, data.y);
    gtk_window_resize(GTK_WINDOW(window), data.width, data.height);
    Send({"initial", "", 0, 0, 0, 0});
  }
  rendering = true;
  auto title = data.text[Title] + " · E" + std::to_string(data.executable) + " / R" + std::to_string(data.release);
  gtk_window_set_title(GTK_WINDOW(window), title.c_str());
  SetLabel(Get(Slot::Greeting), data.ready ? data.text[Greeting] : data.text[Downloading]);
  UpdateImage(Slot::Artwork, data.artwork.bitmap, artwork_path);
  UpdateImage(Slot::LocalizedArtwork, data.artwork.localized_bitmap, localized_artwork_path);

  SetLabel(Get(Slot::LanguageLabel), data.text[Language]);
  AccessibleName(languages.widget, data.text[Language]);
  SetLabel(Get(Slot::ReleaseLabel), data.text[Version]);
  AccessibleName(releases.widget, data.text[Version]);
  std::vector<std::string> language_names, release_names;
  int active_language = -1, active_release = -1;
  for (auto const& locale : data.languages) {
    if (locale == data.language) active_language = static_cast<int>(language_names.size());
    language_names.push_back(LanguageName(locale));
  }
  for (auto release : data.distribution.releases) {
    if (release == data.release) active_release = static_cast<int>(release_names.size());
    release_names.push_back("R" + std::to_string(release));
  }
  languages.Update(std::move(language_names), active_language);
  releases.Update(std::move(release_names), active_release);

  auto display = DescribeDownload(data, view.download->state, Lifecycle());
  gtk_widget_set_sensitive(Get(Slot::Languages), display.interactive && data.ready);
  gtk_widget_set_sensitive(Get(Slot::Releases), display.interactive && data.ready);
  gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(Get(Slot::Progress)),
      display.total ? static_cast<double>(display.done) / display.total : 0);
  AccessibleName(Get(Slot::Progress), display.accessible_name);
  SetButton(Get(Slot::Pause), display.pause);
  gtk_widget_set_sensitive(Get(Slot::Pause), display.pause_enabled);
  SetLabel(Get(Slot::Status), display.status);
  auto quality = Get(Slot::TextureQuality);
  gtk_widget_set_visible(quality, !data.artwork.preset.empty());
  if (!data.artwork.preset.empty()) SetButton(quality, DescribeTextureQuality(data));
  gtk_widget_set_sensitive(quality, !data.restarting);

  if (Lifecycle()) {
    auto lifecycle = DescribeLifecycle(data);
    SetLabel(Get(Slot::Installed), lifecycle.installed);
    SetButton(Get(Slot::Refresh), lifecycle.refresh);
    SetLabel(Get(Slot::Offer), lifecycle.offer);
    SetButton(Get(Slot::UpdateData), lifecycle.update_data);
    SetButton(Get(Slot::UpdateExe), lifecycle.update_exe);
    gtk_widget_set_sensitive(Get(Slot::Refresh), display.interactive && lifecycle.ready);
    gtk_widget_set_sensitive(Get(Slot::UpdateData), display.interactive && lifecycle.data_available);
    gtk_widget_set_sensitive(Get(Slot::UpdateExe), display.interactive && lifecycle.exe_available);
  } else {
    auto note = Get(Slot::Note);
    SetLabel(Get(Slot::NoteLabel), data.text[Note]);
    AccessibleName(note, data.text[Note]);
    if (published_note != data.note) {
      published_note = data.note;
      if (published_note != gtk_entry_get_text(GTK_ENTRY(note)))
        gtk_entry_set_text(GTK_ENTRY(note), published_note.c_str());
    }
    SetButton(Get(Slot::SaveNote), data.text[ApplyNote]);
    SetButton(Get(Slot::AddClone), data.text[AddClone]);
    SetButton(Get(Slot::Slow), data.text[Slow]);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(Get(Slot::Slow)), data.rate != 0);
    SetButton(Get(Slot::Export), data.text[Export]);
    SetButton(Get(Slot::Import), data.text[Import]);
    SetButton(Get(Slot::Broken), data.text[Broken]);
    std::vector<std::string> clone_names;
    for (auto const& clone : data.clones) clone_names.push_back(data.text[Clone] + " " + clone);
    AccessibleName(clones.widget, data.text[Clone]);
    clones.Update(std::move(clone_names));
  }
  QueueLayout();
  rendering = false;

  if (!options.snapshot_file.empty()) {
    auto json = InspectJson(view);
    if (!AtomicWrite(options.snapshot_file, Bytes{json.begin(), json.end()})) Fail("snapshot write failed");
  }
  if (options.native_smoke) RenderSmoke(view, display);
  if (data.restarting) gtk_window_close(GTK_WINDOW(window));
}

void Window::RenderSmoke(LabView const& view, DownloadDisplay const& display) {
  auto const& data = view.data;
  auto list = GTK_LIST_BOX(languages.widget);
  auto english = gtk_list_box_get_row_at_index(list, 0);
  auto russian = gtk_list_box_get_row_at_index(list, 1);
  auto const& phase = view.download->state.phase;
  if (smoke == Smoke::Initial && data.commands_done && data.ready) {
    if (!english || !russian || data.language != "en") Fail("native smoke requires fresh English seed");
    smoke = Smoke::Downloading;
    smoke_active_row = english;
    smoke_clone_count = data.clones.size();
    if (!Lifecycle()) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(Get(Slot::Slow)), TRUE);
    gtk_list_box_select_row(list, russian);
  } else if (smoke == Smoke::Downloading && phase == "progress" && display.done > 0 && display.done < display.total) {
    if (data.language != "en" || gtk_list_box_get_selected_row(list) != smoke_active_row ||
        data.text[Greeting] != gtk_label_get_text(GTK_LABEL(Get(Slot::Greeting))) ||
        !gtk_widget_is_sensitive(Get(Slot::Languages)) || !gtk_widget_is_sensitive(Get(Slot::Releases)) ||
        !gtk_widget_is_sensitive(Get(Slot::Pause)))
      Fail("native controls changed or became unavailable during download");
    smoke = Smoke::Paused;
    gtk_button_clicked(GTK_BUTTON(Get(Slot::Pause)));
    if (Lifecycle()) {
      if (!gtk_widget_is_sensitive(Get(Slot::Refresh))) Fail("native catalog action unavailable during download");
      gtk_button_clicked(GTK_BUTTON(Get(Slot::Refresh)));
    } else {
      smoke_draft = data.note.empty() ? "GTK smoke note" : data.note + " GTK smoke note";
      auto note = Get(Slot::Note);
      gtk_widget_grab_focus(note);
      gtk_entry_set_text(GTK_ENTRY(note), smoke_draft.c_str());
      gtk_widget_grab_focus(Get(Slot::AddClone));
      gtk_button_clicked(GTK_BUTTON(Get(Slot::AddClone)));
    }
  } else if (smoke == Smoke::Paused && phase == "paused" &&
             (Lifecycle() || data.clones.size() == smoke_clone_count + 1)) {
    if (gtk_list_box_get_selected_row(list) != smoke_active_row || display.pause != "Resume" ||
        display.pause != gtk_button_get_label(GTK_BUTTON(Get(Slot::Pause))))
      Fail("native pause differs from the model publication");
    if (!Lifecycle()) {
      auto note = Get(Slot::Note);
      if (gtk_window_get_focus(GTK_WINDOW(window)) == note || data.note == smoke_draft ||
          smoke_draft != gtk_entry_get_text(GTK_ENTRY(note)))
        Fail("native note draft was lost after focus and clone changes");
      smoke = Smoke::SavingDraft;
      gtk_button_clicked(GTK_BUTTON(Get(Slot::SaveNote)));
      return;
    }
    smoke = Smoke::Resuming;
    gtk_button_clicked(GTK_BUTTON(Get(Slot::Pause)));
  } else if (smoke == Smoke::SavingDraft && phase == "paused" && data.note == smoke_draft) {
    smoke = Smoke::Resuming;
    gtk_button_clicked(GTK_BUTTON(Get(Slot::Pause)));
  } else if (smoke == Smoke::Resuming && phase == "activated" && data.language == "ru") {
    if (gtk_list_box_get_selected_row(list) != russian ||
        data.text[Greeting] != gtk_label_get_text(GTK_LABEL(Get(Slot::Greeting))))
      Fail("native language presentation differs from the model publication");
    if (!AtomicWrite(options.profile / "native-smoke.ok", Bytes{'1'})) Fail("native acceptance marker write failed");
    gtk_window_close(GTK_WINDOW(window));
  }
}

void Window::FileDialog(bool save_file) {
  auto const& title = Data().text[save_file ? Export : Import];
  auto dialog = gtk_file_chooser_dialog_new(title.c_str(), GTK_WINDOW(window),
      save_file ? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN,
      "Cancel", GTK_RESPONSE_CANCEL, save_file ? "Save" : "Open", GTK_RESPONSE_ACCEPT, nullptr);
  gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), TRUE);
  auto chooser = GTK_FILE_CHOOSER(dialog);
  auto filter = gtk_file_filter_new();
  gtk_file_filter_set_name(filter, "AppTraverse state (*.ats)");
  gtk_file_filter_add_pattern(filter, "*.ats");
  gtk_file_chooser_add_filter(chooser, filter);
  if (save_file) {
    gtk_file_chooser_set_current_name(chooser, "user.ats");
    gtk_file_chooser_set_do_overwrite_confirmation(chooser, TRUE);
  }
  if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
    auto path = gtk_file_chooser_get_filename(chooser);
    Send({save_file ? "export" : "import", path, 0, 0, 0, 0});
    g_free(path);
  }
  gtk_widget_destroy(dialog);
}

void Window::Create() {
  window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_widget_set_name(window, "AppTraverseUpdateLab");
  gtk_window_set_title(GTK_WINDOW(window), "UpdateLab");
  gtk_window_set_default_size(GTK_WINDOW(window), 820, 720);
  scroller = gtk_scrolled_window_new(nullptr, nullptr);
  gtk_widget_set_can_focus(scroller, FALSE);
  mount = CreateClientMount();
  gtk_container_add(GTK_CONTAINER(window), scroller);
  gtk_container_add(GTK_CONTAINER(scroller), mount);
  viewport = gtk_bin_get_child(GTK_BIN(scroller));

  Label(Slot::Greeting, true);
  gtk_style_context_add_class(gtk_widget_get_style_context(Get(Slot::Greeting)), GTK_STYLE_CLASS_TITLE);
  if (Lifecycle()) Label(Slot::Installed);
  for (auto slot : {Slot::Artwork, Slot::LocalizedArtwork}) {
    Put(slot, gtk_image_new());
    gtk_widget_set_no_show_all(Get(slot), TRUE);
  }
  AccessibleName(Get(Slot::Artwork), "Artwork");
  AccessibleName(Get(Slot::LocalizedArtwork), "Localized artwork");
  Action(Slot::TextureQuality, "texture-quality");
  gtk_widget_set_no_show_all(Get(Slot::TextureQuality), TRUE);
  Label(Slot::LanguageLabel);
  Label(Slot::ReleaseLabel);
  AddList(Slot::Languages, languages, GTK_SELECTION_SINGLE);
  AddList(Slot::Releases, releases, GTK_SELECTION_SINGLE);
  if (Lifecycle()) {
    Action(Slot::Refresh, "refresh");
    Label(Slot::Offer, true);
    Action(Slot::UpdateData, "update-data");
    Action(Slot::UpdateExe, "update-executable");
  } else {
    Label(Slot::NoteLabel);
    Put(Slot::Note, gtk_entry_new());
    Put(Slot::SaveNote, gtk_button_new());
    AddList(Slot::Clones, clones, GTK_SELECTION_NONE);
    Action(Slot::AddClone, "clone");
    Put(Slot::Slow, gtk_check_button_new());
  }
  Put(Slot::Progress, gtk_progress_bar_new());
  Action(Slot::Pause, "pause-download");
  Label(Slot::Status, true);
  if (!Lifecycle()) {
    Put(Slot::Export, gtk_button_new());
    Put(Slot::Import, gtk_button_new());
    Action(Slot::Broken, "broken");
  }

  g_signal_connect(languages.widget, "row-selected", G_CALLBACK(+[](GtkListBox* list, GtkListBoxRow* row, gpointer pointer) {
    auto& self = *static_cast<Window*>(pointer);
    if (self.rendering || !row || !self.ui) return;
    auto const& data = self.Data();
    auto selected = static_cast<std::size_t>(gtk_list_box_row_get_index(row));
    if (data.languages.at(selected) == data.language) return;
    self.Send({"language", data.languages.at(selected), 0, 0, 0, 0});
    // Selection denotes the active language until the whole pack is applied.
    self.rendering = true;
    auto active = std::find(data.languages.begin(), data.languages.end(), data.language);
    auto index = static_cast<int>(active - data.languages.begin());
    gtk_list_box_select_row(list, gtk_list_box_get_row_at_index(list, index));
    self.rendering = false;
  }), this);
  g_signal_connect(releases.widget, "row-selected", G_CALLBACK(+[](GtkListBox* list, GtkListBoxRow* row, gpointer pointer) {
    auto& self = *static_cast<Window*>(pointer);
    if (self.rendering || !row || !self.ui) return;
    auto const& data = self.Data();
    auto release = data.distribution.releases.at(static_cast<std::size_t>(gtk_list_box_row_get_index(row)));
    if (release == data.release) return;
    self.Send({"release", "", static_cast<int>(release), 0, 0, 0});
    self.rendering = true;
    auto active = std::find(data.distribution.releases.begin(), data.distribution.releases.end(), data.release);
    auto index = static_cast<int>(active - data.distribution.releases.begin());
    gtk_list_box_select_row(list, gtk_list_box_get_row_at_index(list, index));
    self.rendering = false;
  }), this);
  if (!Lifecycle()) {
    g_signal_connect(Get(Slot::Note), "activate", G_CALLBACK(+[](GtkEntry*, gpointer pointer) {
      static_cast<Window*>(pointer)->SaveNote();
    }), this);
    g_signal_connect(Get(Slot::SaveNote), "clicked", G_CALLBACK(+[](GtkButton*, gpointer pointer) {
      static_cast<Window*>(pointer)->SaveNote();
    }), this);
    g_signal_connect(Get(Slot::Slow), "toggled", G_CALLBACK(+[](GtkToggleButton* control, gpointer pointer) {
      auto& self = *static_cast<Window*>(pointer);
      if (!self.rendering) self.Send({"rate", "", gtk_toggle_button_get_active(control) ? 65536 : 0, 0, 0, 0});
    }), this);
    g_signal_connect(Get(Slot::Export), "clicked", G_CALLBACK(+[](GtkButton*, gpointer pointer) {
      static_cast<Window*>(pointer)->FileDialog(true);
    }), this);
    g_signal_connect(Get(Slot::Import), "clicked", G_CALLBACK(+[](GtkButton*, gpointer pointer) {
      static_cast<Window*>(pointer)->FileDialog(false);
    }), this);
  }
  g_signal_connect(viewport, "size-allocate", G_CALLBACK(+[](GtkWidget*, GtkAllocation*, gpointer pointer) {
    static_cast<Window*>(pointer)->QueueLayout();
  }), this);
  g_signal_connect(window, "configure-event", G_CALLBACK(+[](GtkWidget*, GdkEventConfigure*, gpointer pointer) -> gboolean {
    static_cast<Window*>(pointer)->QueueLayout();
    return FALSE;
  }), this);
  g_signal_connect(window, "delete-event", G_CALLBACK((+[](GtkWidget*, GdkEvent*, gpointer pointer) -> gboolean {
    auto& self = *static_cast<Window*>(pointer);
    self.closing = true;
    if (self.layout_idle) g_source_remove(self.layout_idle);
    int x{}, y{}, w{}, h{};
    gtk_window_get_position(GTK_WINDOW(self.window), &x, &y);
    gtk_window_get_size(GTK_WINDOW(self.window), &w, &h);
    if (self.ui) self.Send({"frame", "", x, y, w, h});
    self.runtime.RequestStop();
    gtk_main_quit();
    return FALSE;
  })), this);
  gtk_widget_show_all(window);
  QueueLayout();
}
}  // namespace

int RunNative(Options const& options) {
  gtk_init(nullptr, nullptr);
  Window app{options};
  app.Create();
  std::thread model{[&] {
    Session session{options, app.runtime};
    app.result = session.Run([&](auto) {
      g_idle_add(+[](gpointer pointer) -> gboolean {
        auto& app = *static_cast<Window*>(pointer);
        if (!app.closing) app.Render();
        return G_SOURCE_REMOVE;
      }, &app);
    });
  }};
  if (options.auto_close_ms) {
    g_timeout_add(options.auto_close_ms, +[](gpointer pointer) -> gboolean {
      auto& app = *static_cast<Window*>(pointer);
      if (!app.closing) gtk_window_close(GTK_WINDOW(app.window));
      return G_SOURCE_REMOVE;
    }, &app);
  }
  gtk_main();
  app.runtime.RequestStop();
  app.runtime.AbandonUnconsumedPublicationsForTeardown();
  model.join();
  return app.result;
}
}  // namespace update_lab
