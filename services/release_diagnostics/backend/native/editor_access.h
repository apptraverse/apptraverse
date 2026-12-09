#pragma once
#include "protocol.h"
#include <functional>

namespace note {
struct EditorAccountResult {
  bool ok{};
  Writer payload;
  std::string error;
};
using AccountSave = std::function<void(fs::path const&, Bytes const&)>;
bool IsEditorAccountCommand(unsigned);
EditorAccountResult HandleEditorAccountCommand(unsigned, std::string const& app,
    std::string const& email, std::string const& source_uid, Reader&,
    fs::path const& root, AccountSave const& save);
}
