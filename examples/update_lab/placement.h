#pragma once
#include "state_package.h"

namespace update_lab {
enum class RootPlacement : std::uint8_t { Embedded, InstallFile, Download };
struct RootDeclaration {
  ae::ObjId root;
  RootPlacement placement{RootPlacement::InstallFile};
  std::string download;
  AE_REFLECT_MEMBERS(root, placement, download)
};
struct PlacementManifest {
  unsigned release{};
  std::vector<RootDeclaration> roots;
  AE_REFLECT_MEMBERS(release, roots)
};
}
