#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace apptraverse::example::termemo {

struct CommandFile {
  std::string id;
  std::string relative_path;
  std::string title;
  std::string text;
  bool pinned;
  // Exact source bytes, acquired in the same read as the displayed content.
  // This token belongs to the filesystem boundary, outside persistent state.
  std::string revision;
};

struct WorkspaceFiles {
  // Workspace-relative generic UTF-8 paths. An empty path denotes the root.
  std::vector<std::string> folders;
  std::vector<CommandFile> commands;
};

template <class T>
struct FileResult {
  std::optional<T> value;
  std::string error;

  explicit operator bool() const { return value.has_value(); }
};

FileResult<std::filesystem::path> WorkspacePathFromUtf8(std::string_view path);
FileResult<WorkspaceFiles> ReadWorkspace(std::filesystem::path const& root);
FileResult<CommandFile> CreateCommand(std::filesystem::path const& root,
                                      std::string_view folder,
                                      std::string_view title,
                                      std::string_view text, bool pinned);
FileResult<CommandFile> SaveCommand(std::filesystem::path const& root,
                                    CommandFile const& previous,
                                    std::string_view title,
                                    std::string_view text, bool pinned);

// Mutation errors include a user-readable cause. Success returns an empty string.
std::string DeleteCommand(std::filesystem::path const& root,
                          CommandFile const& previous);
std::string CreateFolder(std::filesystem::path const& root,
                         std::string_view parent, std::string_view name);

}  // namespace apptraverse::example::termemo
