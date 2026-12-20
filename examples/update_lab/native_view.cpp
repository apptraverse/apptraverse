#include "native_view.h"

#include <algorithm>
#include <array>

namespace update_lab {
namespace {
using apptraverse::ui::UiLayoutFlow;
using apptraverse::ui::UiLayoutNode;
using Slot = ControlSlot;

UiLayoutNode Control(Slot slot, double width, double height, double grow = 0) {
  UiLayoutNode node;
  node.control_id = static_cast<std::uint32_t>(slot);
  node.min_width = width;
  node.min_height = height;
  node.grow = grow;
  return node;
}

UiLayoutNode Stack(UiLayoutFlow flow, std::vector<UiLayoutNode> controls, double gap = 8) {
  UiLayoutNode node;
  node.flow = flow;
  node.gap = gap;
  node.children = std::move(controls);
  return node;
}

UiLayoutNode Row(std::vector<UiLayoutNode> controls) {
  return Stack(UiLayoutFlow::kHorizontal, std::move(controls), 12);
}

std::string VersionLabel(unsigned release, unsigned executable) {
  return "R" + std::to_string(release) + " / E" + std::to_string(executable);
}

std::string ByteCount(std::uint64_t bytes) {
  return std::to_string(bytes) + " B";
}
}  // namespace

UiLayoutNode BuildWindowLayout(bool lifecycle, bool artwork, bool localized_artwork, bool texture_quality) {
  std::vector<UiLayoutNode> rows;
  rows.push_back(Control(Slot::Greeting, 0, 32));
  if (lifecycle) rows.push_back(Control(Slot::Installed, 0, 22));
  if (artwork || localized_artwork) {
    std::vector<UiLayoutNode> images;
    if (artwork) images.push_back(Control(Slot::Artwork, 120, 88, 1));
    if (localized_artwork) images.push_back(Control(Slot::LocalizedArtwork, 120, 88, 1));
    rows.push_back(Row(std::move(images)));
  }
  if (texture_quality) rows.push_back(Control(Slot::TextureQuality, 230, 32));
  rows.push_back(Row({Control(Slot::LanguageLabel, 160, 22, 1),
                      Control(Slot::ReleaseLabel, 160, 22, 1)}));
  rows.push_back(Row({Control(Slot::Languages, 160, 88, 1),
                      Control(Slot::Releases, 160, 88, 1)}));
  if (lifecycle) {
    rows.push_back(Row({Control(Slot::Refresh, 165, 32), Control(Slot::Offer, 155, 32, 1)}));
    rows.push_back(Row({Control(Slot::UpdateData, 160, 34, 1), Control(Slot::UpdateExe, 160, 34, 1)}));
  } else {
    rows.push_back(Control(Slot::NoteLabel, 0, 22));
    rows.push_back(Row({Control(Slot::Note, 150, 32, 1), Control(Slot::SaveNote, 160, 32)}));
    auto add_clone = Stack(UiLayoutFlow::kVertical, {Control(Slot::AddClone, 160, 32)});
    auto clone_row = Row({Control(Slot::Clones, 150, 80, 1), std::move(add_clone)});
    clone_row.grow = 1;
    rows.push_back(std::move(clone_row));
    rows.push_back(Control(Slot::Slow, 0, 24));
  }
  rows.push_back(Row({Control(Slot::Progress, 120, 18, 1), Control(Slot::Pause, 132, 32)}));
  rows.push_back(Control(Slot::Status, 0, 46));
  if (!lifecycle) {
    rows.push_back(Row({Control(Slot::Export, 125, 32, 1), Control(Slot::Import, 125, 32, 1),
                        Control(Slot::Broken, 175, 32, 1)}));
  }
  auto root = Stack(UiLayoutFlow::kVertical, std::move(rows));
  root.padding = 20;
  return root;
}

std::string DescribeTextureQuality(ViewData const& data) {
  static constexpr std::array english{"Auto", "Low", "Medium", "High"};
  static constexpr std::array russian{"Авто", "Низкая", "Средняя", "Высокая"};
  auto quality = static_cast<std::size_t>(data.artwork.quality);
  auto const& labels = data.language == "ru" ? russian : english;
  auto prefix = data.language == "ru" ? "Детализация " : "Texture quality ";
  return prefix + std::string{labels.at(quality)} + " · " + data.artwork.preset + " · " +
      std::to_string(data.artwork.resolution) + " px";
}

std::string LanguageName(std::string_view locale) {
  if (locale == "en") return "English";
  if (locale == "ru") return "Русский";
  if (locale == "de") return "Deutsch";
  return std::string{locale};
}

DownloadDisplay DescribeDownload(ViewData const& view, DownloadSnapshot const& download, bool lifecycle) {
  DownloadDisplay display;
  for (auto const& file : download.files) {
    if (std::find(download.requested.begin(), download.requested.end(), file.id) == download.requested.end())
      continue;
    display.done += file.received;
    display.total += file.size;
  }
  auto const& phase = download.phase;
  bool paused = phase == "paused";
  bool idle = phase == "idle" || phase == "activated" || phase == "rolled-back";
  auto const& text = view.text;
  display.accessible_name = text.size() == LifecycleTextCount ? text[Percent] : text[Downloading];
  auto paused_text = view.language == "ru" ? "На паузе" : view.language == "de" ? "Pausiert" : "Paused";
  if (view.language == "ru") display.pause = paused ? "Продолжить" : "Пауза";
  else if (view.language == "de") display.pause = paused ? "Fortsetzen" : "Pause";
  else display.pause = paused ? "Resume" : "Pause";
  display.pause_enabled = !view.restarting &&
      (paused || phase == "queued" || phase == "catalog" || phase == "progress");
  display.interactive = !view.restarting && phase != "ready" && phase != "staged";
  auto counts = std::to_string(display.done) + " / " + ByteCount(display.total);
  if (phase == "error") display.status = text[Failure] + " · " + download.message;
  else if (view.restarting) display.status = text[Restart];
  else if (lifecycle && display.total && text.size() == LifecycleTextCount)
    display.status = std::string{paused ? paused_text : idle ? text[Ready].c_str() : text[Percent].c_str()} +
        "  " + std::to_string(display.done * 100 / display.total) + "% · " + counts;
  else display.status = paused ? paused_text : idle ? text[Ready] : text[Downloading];
  if (!lifecycle)
    display.status += " · " + counts + " · " + view.device + "\n" + view.detail + "  " + view.distribution.offer;
  return display;
}

LifecycleDisplay DescribeLifecycle(ViewData const& view) {
  LifecycleDisplay display;
  auto const& text = view.text;
  if (text.size() != LifecycleTextCount) return display;
  display.ready = true;
  display.installed = text[InstalledVersion] + "  " + VersionLabel(view.release, view.executable);
  display.refresh = text[Refresh];
  auto const& extra = view.distribution.lifecycle;
  display.data_available = extra.data_only;
  display.exe_available = extra.replace_executable;
  display.update_data = text[UpdateData];
  display.update_exe = text[UpdateExecutable];
  if (display.data_available) display.update_data += " · " + ByteCount(extra.data_bytes);
  if (display.exe_available) display.update_exe += " · " + ByteCount(extra.download_bytes);
  if (extra.release == kLatest) display.offer = view.commands_done ? view.distribution.offer : text[Checking];
  else if (extra.release == view.release && !extra.replace_executable) display.offer = text[UpToDate];
  else display.offer = text[NewVersion] + "  " + VersionLabel(extra.release, extra.executable);
  return display;
}
}  // namespace update_lab
