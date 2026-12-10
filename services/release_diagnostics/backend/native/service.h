#pragma once
#include "document.h"
#include <map>

namespace note {
class Service {
 public:
  Service(fs::path root, std::vector<fs::path> replicas, fs::path bootstrap,
          fs::path diagnostics = {});
  ~Service();
  bool StartupReady() const;
  std::string StartupError() const;
  Frame Handle(std::string const& uid, Frame request);
  bool Backup(fs::path const& destination, std::size_t keep = 8);

 private:
  struct Private;
  std::unique_ptr<Private> state_;
};
}
