#include "files.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <random>
#include <set>
#include <stdexcept>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace apptraverse::example::termemo {
namespace {

namespace fs = std::filesystem;
constexpr std::string_view kMetadata{"<!-- apptraverse-command S0 "};
constexpr std::string_view kMetadataEnd{" -->"};
constexpr std::string_view kSuffix{".cmd.md"};
constexpr std::string_view kStagePrefix{".termemo-stage-"};
constexpr std::uintmax_t kMaximumBytes = 4U * 1024 * 1024;

[[noreturn]] void Fail(std::string const& message) {
  throw std::runtime_error{message};
}

std::string GenericUtf8(fs::path const& path) {
  auto const bytes = path.generic_u8string();
  return {reinterpret_cast<char const*>(bytes.data()), bytes.size()};
}

fs::path Utf8Path(std::string_view path) {
  auto const* first = reinterpret_cast<char8_t const*>(path.data());
  return fs::path{std::u8string_view{first, path.size()}};
}

bool IsValidUtf8(std::string_view value) {
  for (std::size_t i = 0; i < value.size();) {
    auto const first = static_cast<unsigned char>(value[i++]);
    if (first == 0) return false;
    if (first < 0x80) continue;
    unsigned extra{};
    std::uint32_t cp{};
    if (first >= 0xc2 && first <= 0xdf) {
      extra = 1;
      cp = first & 0x1f;
    } else if (first >= 0xe0 && first <= 0xef) {
      extra = 2;
      cp = first & 0x0f;
    } else if (first >= 0xf0 && first <= 0xf4) {
      extra = 3;
      cp = first & 0x07;
    } else {
      return false;
    }
    if (value.size() - i < extra) return false;
    for (unsigned j = 0; j < extra; ++j) {
      auto const next = static_cast<unsigned char>(value[i++]);
      if ((next & 0xc0) != 0x80) return false;
      cp = (cp << 6) | (next & 0x3f);
    }
    if ((extra == 2 && (cp < 0x800 || (cp >= 0xd800 && cp <= 0xdfff))) ||
        (extra == 3 && (cp < 0x10000 || cp > 0x10ffff))) {
      return false;
    }
  }
  return true;
}

bool IsDeviceName(std::string_view name) {
  auto const stop = name.find('.');
  std::string base{name.substr(0, stop)};
  for (char& c : base) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - ('a' - 'A'));
  }
  if (base == "CON" || base == "PRN" || base == "AUX" || base == "NUL") return true;
  return (base.starts_with("COM") || base.starts_with("LPT")) &&
         base.size() == 4 && base[3] >= '0' && base[3] <= '9';
}

bool IsPathName(std::string_view name) {
  if (name.empty() || name.size() > 180 || name == "." || name == ".." ||
      name.front() == '.' || name.back() == ' ' || name.back() == '.' ||
      !IsValidUtf8(name) || IsDeviceName(name)) return false;
  return std::none_of(name.begin(), name.end(), [](unsigned char c) {
    return c < 32 || c == 127 || std::string_view{"\\/:*?\"<>|"}.find(c) != std::string_view::npos;
  });
}

bool IsTitle(std::string_view value) {
  return !value.empty() && value.size() <= 512 && IsValidUtf8(value) &&
         value.find_first_not_of(" \t") != std::string_view::npos &&
         value.find_first_of("\r\n") == std::string_view::npos;
}

bool IsLink(fs::path const& path, fs::file_status status) {
  if (fs::is_symlink(status)) return true;
#ifdef _WIN32
  auto const attributes = GetFileAttributesW(path.c_str());
  return attributes != INVALID_FILE_ATTRIBUTES &&
         (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
#else
  (void)path;
  return false;
#endif
}

fs::path CheckedRoot(fs::path const& root) {
  if (root.empty()) Fail("Choose an existing workspace directory.");
  auto const absolute = fs::absolute(root).lexically_normal();
  auto const status = fs::symlink_status(absolute);
  if (IsLink(absolute, status) || !fs::is_directory(status)) {
    Fail("The workspace must be an existing directory.");
  }
  return fs::canonical(absolute);
}

fs::path CheckedFolder(fs::path const& root, std::string_view relative) {
  auto current = root;
  while (!relative.empty()) {
    auto const boundary = relative.find('/');
    auto const component = relative.substr(0, boundary);
    if (!IsPathName(component)) Fail("Invalid workspace folder name.");
    current /= Utf8Path(component);
    auto const status = fs::symlink_status(current);
    if (IsLink(current, status) || !fs::is_directory(status)) {
      Fail("A workspace folder is missing or is a link.");
    }
    if (boundary == std::string_view::npos) break;
    relative.remove_prefix(boundary + 1);
    if (relative.empty()) Fail("Invalid workspace folder path.");
  }
  return current;
}

fs::path CheckedFile(fs::path const& root, std::string_view relative) {
  if (relative.starts_with('/')) Fail("Invalid relative command file path.");
  auto const slash = relative.rfind('/');
  auto const name = slash == std::string_view::npos ? relative : relative.substr(slash + 1);
  if (!IsPathName(name) || !name.ends_with(kSuffix)) Fail("Invalid command file name.");
  auto const directory = slash == std::string_view::npos ? root : CheckedFolder(root, relative.substr(0, slash));
  auto const file = directory / Utf8Path(name);
  auto const status = fs::symlink_status(file);
  if (IsLink(file, status) || !fs::is_regular_file(status)) {
    Fail("The command file moved, disappeared or became a link. Refresh the workspace.");
  }
  return file;
}

std::string NewId() {
  std::random_device random;
  constexpr std::string_view hex{"0123456789abcdef"};
  std::string id;
  id.reserve(32);
  for (int i = 0; i < 16; ++i) {
    unsigned const byte = random() & 255U;
    id.push_back(hex[byte >> 4]);
    id.push_back(hex[byte & 15]);
  }
  return id;
}

bool IsId(std::string_view id) {
  return id.size() == 32 && std::all_of(id.begin(), id.end(), [](unsigned char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
  });
}

std::string Encode(std::string_view id, std::string_view title,
                   std::string_view text, bool pinned) {
  if (!IsTitle(title)) Fail("A command needs a nonempty, single-line UTF-8 title.");
  if (!IsValidUtf8(text)) Fail("The command must contain UTF-8 text.");
  if (text.size() + title.size() + 128 > kMaximumBytes) Fail("The command exceeds the 4 MiB file limit.");
  std::size_t run{}, longest{};
  for (char c : text) {
    run = c == '`' ? run + 1 : 0;
    longest = std::max(longest, run);
  }
  std::string const fence(std::max<std::size_t>(3, longest + 1), '`');
  if (text.size() + title.size() + fence.size() * 2 + 128 > kMaximumBytes) {
    Fail("The command exceeds the 4 MiB file limit.");
  }
  std::string bytes{kMetadata};
  bytes.append(id).append(pinned ? " 1" : " 0").append(kMetadataEnd);
  bytes.append("\n# ").append(title).append("\n\n").append(fence).append("sh\n");
  bytes.append(text).append("\n").append(fence).append("\n");
  return bytes;
}

std::string_view Line(std::string_view& rest) {
  auto const boundary = rest.find('\n');
  auto line = rest.substr(0, boundary);
  rest = boundary == std::string_view::npos ? std::string_view{} : rest.substr(boundary + 1);
  if (line.ends_with('\r')) line.remove_suffix(1);
  return line;
}

CommandFile Decode(std::string const& relative, std::string bytes) {
  std::string_view rest{bytes};
  if (rest.starts_with("\xef\xbb\xbf")) rest.remove_prefix(3);
  auto meta = Line(rest);
  if (!meta.starts_with(kMetadata) || !meta.ends_with(kMetadataEnd)) {
    Fail("File does not contain an S0 command: " + relative);
  }
  meta.remove_prefix(kMetadata.size());
  meta.remove_suffix(kMetadataEnd.size());
  auto const id = meta.substr(0, 32);
  if (!IsId(id) || (meta.substr(32) != " 0" && meta.substr(32) != " 1")) {
    Fail("Invalid command metadata: " + relative);
  }
  auto const heading = Line(rest);
  if (!heading.starts_with("# ") || !IsTitle(heading.substr(2)) || !Line(rest).empty()) {
    Fail("Invalid command title: " + relative);
  }
  auto const opening = Line(rest);
  auto const count = opening.find_first_not_of('`');
  if (count == std::string_view::npos || count < 3 || opening.substr(count) != "sh") {
    Fail("Missing shell code fence: " + relative);
  }
  while (rest.ends_with('\n') || rest.ends_with('\r')) rest.remove_suffix(1);
  auto const boundary = rest.rfind('\n');
  if (boundary == std::string_view::npos || rest.substr(boundary + 1) != opening.substr(0, count)) {
    Fail("Missing closing shell code fence: " + relative);
  }
  // The structural newline follows the code. With CRLF editor output the
  // structural CR belongs to that newline. Raw body line endings stay intact.
  auto body = rest.substr(0, boundary);
  auto const header_newline = bytes.find('\n');
  if (header_newline != std::string::npos && header_newline != 0 &&
      bytes[header_newline - 1] == '\r' && body.ends_with('\r')) {
    body.remove_suffix(1);
  }
  if (!IsValidUtf8(body)) Fail("Invalid UTF-8 command body: " + relative);
  auto parsed = CommandFile{std::string{id}, relative, std::string{heading.substr(2)},
                            std::string{body}, meta[33] == '1', {}};
  parsed.revision = std::move(bytes);
  return parsed;
}

std::string ReadBytes(fs::path const& file) {
  std::ifstream input{file, std::ios::binary};
  if (!input) Fail("Cannot read command file: " + GenericUtf8(file.filename()));
  std::string bytes;
  char buffer[8192];
  while (input.read(buffer, sizeof(buffer)) || input.gcount() > 0) {
    bytes.append(buffer, static_cast<std::size_t>(input.gcount()));
    if (bytes.size() > kMaximumBytes) Fail("Command file exceeds 4 MiB: " + GenericUtf8(file.filename()));
  }
  if (input.bad() || !input.eof()) Fail("Cannot finish reading command file: " + GenericUtf8(file.filename()));
  return bytes;
}

class WorkspaceLock {
 public:
  explicit WorkspaceLock(fs::path const& root) {
    auto const path = root / ".termemo-lock";
    auto const status = fs::symlink_status(path);
    if (IsLink(path, status) || (fs::exists(status) && !fs::is_regular_file(status))) {
      Fail("Invalid workspace lock file.");
    }
#ifdef _WIN32
    handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                          nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle_ == INVALID_HANDLE_VALUE) Fail("Cannot open the workspace for writing.");
    if (!LockFileEx(handle_, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &lock_)) {
      CloseHandle(handle_);
      Fail("Another editor is updating the workspace. Try again.");
    }
#else
    descriptor_ = open(path.c_str(), O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (descriptor_ < 0) Fail("Cannot open the workspace for writing.");
    if (flock(descriptor_, LOCK_EX | LOCK_NB) != 0) {
      close(descriptor_);
      Fail("Another editor is updating the workspace. Try again.");
    }
#endif
  }

  WorkspaceLock(WorkspaceLock const&) = delete;
  WorkspaceLock& operator=(WorkspaceLock const&) = delete;

  ~WorkspaceLock() {
#ifdef _WIN32
    UnlockFileEx(handle_, 0, 1, 0, &lock_);
    CloseHandle(handle_);
#else
    close(descriptor_);
#endif
  }

 private:
#ifdef _WIN32
  HANDLE handle_{INVALID_HANDLE_VALUE};
  OVERLAPPED lock_{};
#else
  int descriptor_{-1};
#endif
};

class StagedWrite {
 public:
  explicit StagedWrite(fs::path const& directory)
      : directory_{directory / Utf8Path(std::string{kStagePrefix} + NewId())},
        file_{directory_ / "command"} {
    if (!fs::create_directory(directory_)) Fail("Cannot stage the command file.");
  }
  StagedWrite(StagedWrite const&) = delete;
  StagedWrite& operator=(StagedWrite const&) = delete;
  ~StagedWrite() {
    std::error_code ignored;
    fs::remove(file_, ignored);
    fs::remove(directory_, ignored);
  }
  void Write(std::string const& bytes) const {
    std::ofstream output{file_, std::ios::binary};
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    output.close();
    if (!output) Fail("Cannot write the temporary command file.");
#ifdef _WIN32
    auto const handle = CreateFileW(file_.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) Fail("Cannot open the temporary command for flushing.");
    auto const written = FlushFileBuffers(handle);
    CloseHandle(handle);
    if (!written) Fail("Cannot flush the temporary command file.");
#else
    auto const descriptor = open(file_.c_str(), O_WRONLY | O_CLOEXEC);
    if (descriptor < 0) Fail("Cannot open the temporary command for flushing.");
    auto const written = fsync(descriptor);
    close(descriptor);
    if (written != 0) Fail("Cannot flush the temporary command file.");
#endif
  }
  void Publish(fs::path const& target, bool replace) const {
#ifdef _WIN32
    DWORD flags = MOVEFILE_WRITE_THROUGH;
    if (replace) flags |= MOVEFILE_REPLACE_EXISTING;
    if (!MoveFileExW(file_.c_str(), target.c_str(), flags)) {
      auto const error = GetLastError();
      throw std::system_error{static_cast<int>(error), std::system_category(),
                              "Cannot publish the command file"};
    }
#else
    if (replace) {
      fs::rename(file_, target);
    } else {
      // Same filesystem. Publishing the link fails if another writer already
      // owns the destination, even between the existence check and this call.
      fs::create_hard_link(file_, target);
    }
#endif
  }

 private:
  fs::path directory_, file_;
};

std::string MakeFileName(std::string_view title, std::string_view id) {
  std::string stem;
  for (unsigned char c : title) {
    if (stem.size() == 40) break;
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9')) {
      stem.push_back(static_cast<char>(c));
    } else if (!stem.empty() && stem.back() != '-') {
      stem.push_back('-');
    }
  }
  if (stem.ends_with('-')) stem.pop_back();
  if (stem.empty()) stem = "command";
  stem.append("-").append(id.substr(0, 12)).append(kSuffix);
  return stem;
}

void CheckRevision(fs::path const& file, CommandFile const& previous) {
  if (ReadBytes(file) != previous.revision) {
    Fail("The command changed on disk. Refresh or reopen the command before saving it.");
  }
}

template <class Function>
auto AtFilesystemBoundary(Function&& operation) -> FileResult<decltype(operation())> {
  try {
    return {operation(), {}};
  } catch (std::exception const& e) {
    return {std::nullopt, e.what()};
  }
}

template <class Function>
std::string MutateAtFilesystemBoundary(Function&& operation) {
  try {
    operation();
    return {};
  } catch (std::exception const& e) {
    return e.what();
  }
}

}  // namespace

FileResult<fs::path> WorkspacePathFromUtf8(std::string_view path) {
  return AtFilesystemBoundary([&] {
    if (path.empty() || !IsValidUtf8(path)) Fail("Choose a valid UTF-8 workspace path.");
    auto result = Utf8Path(path);
    if (!result.is_absolute()) Fail("Choose an absolute workspace path.");
    return result;
  });
}

FileResult<WorkspaceFiles> ReadWorkspace(fs::path const& root) {
  return AtFilesystemBoundary([&] {
    auto const directory = CheckedRoot(root);
    WorkspaceFiles snapshot{{""}, {}};
    std::set<std::string> ids;
    for (fs::recursive_directory_iterator it{directory}, end; it != end; ++it) {
      auto const name = GenericUtf8(it->path().filename());
      auto const status = it->symlink_status();
      if (IsLink(it->path(), status) || !IsPathName(name)) {
        it.disable_recursion_pending();
        continue;
      }
      auto const relative = GenericUtf8(it->path().lexically_relative(directory));
      if (fs::is_directory(status)) {
        snapshot.folders.push_back(relative);
      } else if (fs::is_regular_file(status) && name.ends_with(kSuffix)) {
        auto entry = Decode(relative, ReadBytes(it->path()));
        if (!ids.insert(entry.id).second) Fail("Duplicate command ID: " + relative);
        snapshot.commands.push_back(std::move(entry));
      }
    }
    std::sort(snapshot.folders.begin(), snapshot.folders.end());
    std::sort(snapshot.commands.begin(), snapshot.commands.end(), [](auto const& a, auto const& b) {
      return a.relative_path < b.relative_path;
    });
    return snapshot;
  });
}

FileResult<CommandFile> CreateCommand(fs::path const& root, std::string_view folder,
                                      std::string_view title, std::string_view text, bool pinned) {
  return AtFilesystemBoundary([&] {
    auto const id = NewId();
    auto const base = CheckedRoot(root);
    WorkspaceLock lock{base};
    auto const directory = CheckedFolder(base, folder);
    auto const file = directory / Utf8Path(MakeFileName(title, id));
    auto const relative = GenericUtf8(file.lexically_relative(base));
    auto result = Decode(relative, Encode(id, title, text, pinned));
    StagedWrite staged{directory};
    staged.Write(result.revision);
    staged.Publish(file, false);
    return result;
  });
}

FileResult<CommandFile> SaveCommand(fs::path const& root, CommandFile const& previous,
                                    std::string_view title, std::string_view text, bool pinned) {
  return AtFilesystemBoundary([&] {
    auto const base = CheckedRoot(root);
    WorkspaceLock lock{base};
    auto const file = CheckedFile(base, previous.relative_path);
    if (!IsId(previous.id)) Fail("Invalid command identity.");
    auto result = Decode(previous.relative_path, Encode(previous.id, title, text, pinned));
    StagedWrite staged{file.parent_path()};
    staged.Write(result.revision);
    CheckRevision(file, previous);
    staged.Publish(file, true);
    return result;
  });
}

std::string DeleteCommand(fs::path const& root, CommandFile const& previous) {
  return MutateAtFilesystemBoundary([&] {
    auto const base = CheckedRoot(root);
    WorkspaceLock lock{base};
    auto const file = CheckedFile(base, previous.relative_path);
    CheckRevision(file, previous);
    if (!fs::remove(file)) Fail("The command already moved or disappeared.");
  });
}

std::string CreateFolder(fs::path const& root, std::string_view parent, std::string_view name) {
  return MutateAtFilesystemBoundary([&] {
    if (!IsPathName(name)) Fail("Choose a valid folder name.");
    auto const base = CheckedRoot(root);
    WorkspaceLock lock{base};
    auto const directory = CheckedFolder(base, parent);
    if (!fs::create_directory(directory / Utf8Path(name))) Fail("A folder with that name already exists.");
  });
}

}  // namespace apptraverse::example::termemo
