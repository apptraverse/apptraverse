#include "files.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {

namespace fs = std::filesystem;
using namespace apptraverse::example::termemo;

void Check(bool ok, std::string_view note) {
  if (!ok) throw std::runtime_error{std::string{note}};
}

class TestDirectory {
 public:
  TestDirectory() {
    auto const stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    path = fs::temp_directory_path() / ("apptraverse-termemo-files-" + std::to_string(stamp));
    Check(fs::create_directory(path), "create test fixture root");
  }

  ~TestDirectory() {
    std::error_code ignored;
    // path is private to this test and owned from the successful mkdir above.
    fs::remove_all(path, ignored);
  }
  fs::path path;
};

void Write(fs::path const& path, std::string_view bytes) {
  std::ofstream out{path, std::ios::binary};
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  out.close();
  Check(static_cast<bool>(out), "write synthetic external command");
}

std::string Replace(std::string text, std::string_view from, std::string_view to) {
  auto const position = text.find(from);
  Check(position != std::string::npos, "source bytes are in fixture");
  text.replace(position, from.size(), to);
  return text;
}

void TestWorkspace(fs::path const& root) {
  auto empty = ReadWorkspace(root);
  Check(empty && empty.value->commands.empty() && empty.value->folders == std::vector<std::string>{""},
        "opening an empty workspace is normal");
  Check(CreateFolder(root, "", "Projects").empty(), "create parent folder");
  Check(CreateFolder(root, "Projects", "build notes").empty(), "create nested folder");
  Check(!CreateFolder(root, "Projects", "build notes").empty(), "existing folder was reported");
  Check(!CreateFolder(root, "../outside", "child").empty(), "cannot create outside root");
  Check(!CreateFolder(root, "", "NUL").empty(), "platform-neutral filename rejects reserved device names");
  Check(!CreateCommand(root, "Projects", "not\nvalid", "journal", false), "cannot encode a multiline title");

  std::string const command{"echo ''\n````\n   # Keep original spaces and delimiters\r\n\n"};
  auto made = CreateCommand(root, "Projects/build notes", "Git build checklist", command, false);
  Check(static_cast<bool>(made), made.error);
  auto const original = *made.value;
  Check(original.relative_path.starts_with("Projects/build notes/") &&
        original.relative_path.ends_with(".cmd.md") && original.text == command,
        "store one Markdown file in the required folder with exact command text");
  Write(root / "unrelated.md", "# Unrelated Markdown");

  auto reopened = ReadWorkspace(root);
  Check(static_cast<bool>(reopened), reopened.error);
  Check(reopened.value->commands.size() == 1 && reopened.value->folders.size() == 3 &&
        reopened.value->commands[0].id == original.id &&
        reopened.value->commands[0].revision == original.revision &&
        reopened.value->commands[0].text == command,
        "read nested commands with the precise source revision and ignore unrelated files");

  auto const old_path = root / original.relative_path;
  auto const external = Replace(original.revision, "echo ''", "echo external");
  Write(old_path, external);
  Check(!SaveCommand(root, original, original.title, "stale edit", false), "stale edit must fail");
  Check(!DeleteCommand(root, original).empty(), "stale delete must fail");
  auto refreshed = ReadWorkspace(root);
  Check(refreshed && refreshed.value->commands[0].text.starts_with("echo external") &&
        refreshed.value->commands[0].revision == external,
        "refresh yields the external edit unchanged");

  auto saved = SaveCommand(root, refreshed.value->commands[0], "Updated title", "line one\nline two\n", true);
  Check(saved && saved.value->id == original.id && saved.value->pinned &&
        saved.value->relative_path == original.relative_path &&
        saved.value->text == "line one\nline two\n",
        "fresh file edit keeps identity and path and persists pin preference");

  auto const moved_path = old_path.parent_path() / "Renamed on disk.cmd.md";
  fs::rename(old_path, moved_path);
  auto moved = ReadWorkspace(root);
  Check(moved && moved.value->commands.size() == 1 &&
        moved.value->commands[0].id == original.id &&
        moved.value->commands[0].relative_path.ends_with("Renamed on disk.cmd.md"),
        "refresh follows a file renamed externally by stable identity");
  Check(!SaveCommand(root, *saved.value, "Updated title", "stale path", true),
        "save must refuse a previously moved file");

  auto changed = moved.value->commands[0];
  // Simulate an editor that changes all physical line endings to CRLF.
  std::string crlf;
  for (char c : changed.revision) {
    if (c == '\n') crlf.push_back('\r');
    crlf.push_back(c);
  }
  Write(moved_path, crlf);
  auto windows_text = ReadWorkspace(root);
  Check(windows_text && windows_text.value->commands[0].text == "line one\r\nline two\r\n",
        "read standard CRLF after external editing");

  auto invalid = windows_text.value->commands[0];
  invalid.relative_path = "/Renamed on disk.cmd.md";
  Check(!DeleteCommand(root, invalid).empty(), "reject rooted paths before touching the file");
  Check(DeleteCommand(root, windows_text.value->commands[0]).empty(), "delete exact observed command");
  Check(!fs::exists(moved_path) && fs::exists(root / "unrelated.md"), "delete only the requested file");
  Write(root / "broken.cmd.md", "# Invalid command");
  Check(!ReadWorkspace(root), "report invalid stamped command file without replacing the snapshot");
}

void TestLinksAndDuplicateIds(fs::path const& root) {
  auto const workspace = root / "workspace";
  auto const outside = root / "outside";
  fs::create_directory(workspace);
  fs::create_directory(outside);
  auto const private_command = CreateCommand(outside, "", "Outer", "echo outside", false);
  Check(static_cast<bool>(private_command), private_command.error);
  std::error_code link_error;
  fs::create_directory_symlink(outside, workspace / "Linked", link_error);
  if (!link_error) {
    auto const skipped = ReadWorkspace(workspace);
    Check(skipped && skipped.value->commands.empty(), "scanner must not follow a directory link");
    Check(!CreateCommand(workspace, "Linked", "Outside", "echo no", false),
          "write must not traverse a workspace link");
  }
  auto const first = CreateCommand(workspace, "", "Original", "echo data", true);
  Check(static_cast<bool>(first), first.error);
  Write(workspace / "Duplicate.cmd.md", first.value->revision);
  Check(!ReadWorkspace(workspace), "duplicate identity must be flagged");
}

void TestUnicodeWorkspace(fs::path const& root) {
  std::string const folder{"Reports 📁"};
  std::string const title{"Build 📁"};
  std::string const text{"echo 'Example ñ'\n"};
  Check(CreateFolder(root, "", folder).empty(), "create a UTF-8 folder");
  auto created = CreateCommand(root, folder, title, text, false);
  Check(created && created.value->relative_path.starts_with(folder + "/"),
        "store a command inside a UTF-8 path");
  auto reopened = ReadWorkspace(root);
  Check(reopened && reopened.value->commands.size() == 1 &&
        reopened.value->commands[0].title == title && reopened.value->commands[0].text == text,
        "read UTF-8 name and command without re-encoding");

  auto const native = (root / fs::path{u8"Reports 📁"}).generic_u8string();
  auto absolute = WorkspacePathFromUtf8({reinterpret_cast<char const*>(native.data()), native.size()});
  Check(absolute && ReadWorkspace(*absolute.value), "convert and open an absolute UTF-8 workspace");
  Check(!WorkspacePathFromUtf8("relative/path") && !WorkspacePathFromUtf8("\xc0\x80"),
        "reject relative workspace paths and invalid UTF-8");
}

}  // namespace

int main() {
  try {
    TestDirectory scenario;
    TestWorkspace(scenario.path);
    TestDirectory boundaries;
    TestLinksAndDuplicateIds(boundaries.path);
    TestDirectory unicode;
    TestUnicodeWorkspace(unicode.path);
    std::cout << "PASS Markdown round-trip, stable identity, stale edit rejection, and workspace boundaries\n";
    return 0;
  } catch (std::exception const& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
