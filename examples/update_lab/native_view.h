#pragma once

#include "model.h"

namespace update_lab {

enum class ControlSlot : std::uint32_t {
  Greeting = 1, Installed, Artwork, LocalizedArtwork, LanguageLabel, ReleaseLabel,
  Languages, Releases, Refresh, Offer, UpdateData, UpdateExe, NoteLabel, Note,
  SaveNote, Clones, AddClone, Slow, Progress, Pause, Status, Export, Import, Broken,
  TextureQuality
};

apptraverse::ui::UiLayoutNode BuildWindowLayout(bool lifecycle, bool artwork, bool localized_artwork,
    bool texture_quality = false);
std::string DescribeTextureQuality(ViewData const&);

struct DownloadDisplay {
  std::uint64_t done{}, total{};
  std::string status, pause, accessible_name;
  bool pause_enabled{}, interactive{};
};
DownloadDisplay DescribeDownload(ViewData const&, DownloadSnapshot const&, bool lifecycle);

struct LifecycleDisplay {
  std::string installed, refresh, offer, update_data, update_exe;
  bool data_available{}, exe_available{}, ready{};
};
LifecycleDisplay DescribeLifecycle(ViewData const&);
std::string LanguageName(std::string_view locale);

}  // namespace update_lab
