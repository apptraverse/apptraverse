#pragma once
#include "protocol.h"
#include <functional>
#include <optional>

namespace note {
struct EditorAccountResult {
  bool ok{};
  Writer payload;
  std::string error;
};
using AccountSave = std::function<bool(fs::path const&, Bytes const&)>;
inline bool ReadAccountRecord(fs::path const& path, std::optional<Bytes>& result,
                               std::size_t maximum = 8192) {
  std::error_code error;
  bool const exists = fs::exists(path, error);
  if (error) return false;
  if (!exists) { result.reset(); return true; }
  Bytes bytes;
  if (!update_lab::ReadFile(path, bytes, maximum)) return false;
  result = std::move(bytes);
  return true;
}
bool ResolveEditorMemberAccount(fs::path const& root, std::string const& app,
    std::uint32_t document, std::string const& endpoint, std::string& account);
bool IsEditorAccountCommand(unsigned);
EditorAccountResult HandleEditorAccountCommand(unsigned, std::string const& app,
    std::string const& email, std::string const& source_uid, Reader&,
    fs::path const& root, AccountSave const& save);
}
