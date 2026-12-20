#pragma once
#include "wire.h"
#include "aether-objects/domain_storage/ram_domain_storage.h"
namespace update_lab {
struct PublishedTexture {
  TextureSelection selection;
  Bytes package;
};
std::vector<PublishedTexture> BuildTexturePresets(unsigned release, ae::RamDomainStorage& install_file);
Bytes ReadInput(fs::path const& path);
void WriteOutput(fs::path const& path, Bytes const& bytes);
int PublishStore(int argc, char** argv);
}
