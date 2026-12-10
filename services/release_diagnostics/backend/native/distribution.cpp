#include "distribution.h"
#include <algorithm>
#include <fstream>
#include <set>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

namespace note {
namespace {

EditorAccountResult Reject(char const* reason) { return {false, {}, reason}; }
bool Safe(fs::path const& root, fs::path const& relative) {
  auto path = root;
  std::error_code error;
  if (!fs::is_directory(root, error) || error || fs::is_symlink(root, error) || error) return false;
  for (auto const& part : relative) {
    if (part == ".." || part == "." || part.empty()) return false;
    path /= part;
    auto status = fs::symlink_status(path, error);
    if (error == std::errc::no_such_file_or_directory) { error.clear(); continue; }
    if (error || fs::is_symlink(status)) return false;
  }
  return true;
}
bool Read(fs::path const& path, std::optional<Bytes>& bytes, std::size_t limit = 48 * 1024) {
  return ReadAccountRecord(path, bytes, limit);
}
bool Append(fs::path const& path, Bytes const& bytes) {
  std::error_code error;
  fs::create_directories(path.parent_path(), error);
  if (error) return false;
  int file = open(path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_NOFOLLOW, 0600);
  if (file < 0) return false;
  std::size_t offset = 0; bool ok = true;
  while (offset < bytes.size()) {
    auto count = write(file, bytes.data() + offset, bytes.size() - offset);
    if (count <= 0) { ok = false; break; }
    offset += static_cast<std::size_t>(count);
  }
  if (fsync(file) != 0) ok = false;
  if (close(file) != 0) ok = false;
  int directory = open(path.parent_path().c_str(), O_RDONLY | O_DIRECTORY);
  if (directory < 0) return false;
  if (fsync(directory) != 0) ok = false;
  if (close(directory) != 0) ok = false;
  return ok;
}
bool PublicRead(fs::path const& store, fs::path const& path) {
  // Named default ACL entries are initially masked by AtomicWrite's mode0600.
  // Enable only read/traverse for public output, inside this provisioned app.
  std::error_code error;
  fs::permissions(path, fs::perms::group_read, fs::perm_options::add, error);
  if (error) return false;
  for (auto directory = path.parent_path(); ; directory = directory.parent_path()) {
    fs::permissions(directory, fs::perms::group_read | fs::perms::group_exec, fs::perm_options::add, error);
    if (error) return false;
    if (directory == store) return true;
    if (directory.empty() || directory == directory.root_path()) return false;
  }
}
bool PublicWrite(fs::path const& store, fs::path const& relative, Bytes const& bytes) {
  auto pending = relative; pending += ".rpc-pending";
  if (!Safe(store, pending) || !Safe(store, relative) ||
      !update_lab::AtomicWrite(store / pending, bytes) || !PublicRead(store, store / pending)) return false;
  int file = open((store / pending).c_str(), O_RDONLY | O_NOFOLLOW);
  if (file < 0) return false;
  bool ok = fsync(file) == 0;
  if (close(file) != 0) ok = false;
  if (!ok) return false;
  std::error_code error;
  fs::rename(store / pending, store / relative, error);
  if (error) return false;
  int directory = open((store / relative).parent_path().c_str(), O_RDONLY | O_DIRECTORY);
  if (directory < 0) return false;
  ok = fsync(directory) == 0;
  if (close(directory) != 0) ok = false;
  return ok;
}
bool Immutable(fs::path const& path, Bytes const& bytes) {
  std::optional<Bytes> old;
  return Read(path, old, update_lab::kMaxBlobSize) &&
      (old ? *old == bytes : update_lab::AtomicWrite(path, bytes));
}
fs::path ChannelPath(std::string const& channel) {
  return channel == "stable" ? fs::path{"catalog.bin"} : fs::path{"channels/beta/catalog.bin"};
}
bool Channel(std::string const& value) { return value == "stable" || value == "beta"; }
// Native catalogs and all their file references are untrusted upload input.
bool CatalogValid(Bytes const& bytes, update_lab::Catalog& catalog) {
  if (bytes.size() > artifact_chunk || !update_lab::ReadCatalog(bytes, catalog) || update_lab::Encode(catalog) != bytes || catalog.platforms.empty() ||
      catalog.releases.empty() || catalog.releases.size() > 128 || catalog.components.size() > 512)
    return false;
  std::set<std::string> ids, paths;
  for (auto const& file : catalog.components)
    if (file.id.empty() || file.id.size() > 256 || !ids.insert(file.id).second ||
        !DistributionPath(file.path) || file.path == "catalog.bin" || !paths.insert(file.path).second ||
        !file.size || file.size > update_lab::kMaxBlobSize) return false;
  std::set<unsigned> releases;
  for (auto const& release : catalog.releases) {
    if (!releases.insert(release.id).second || release.id > catalog.generation || !ids.count(release.supply)) return false;
    std::set<std::string> locales;
    for (auto const& language : release.languages)
      if (!Identifier(language.locale) || !locales.insert(language.locale).second ||
          (!language.full.empty() && !ids.count(language.full))) return false;
  }
  for (auto const& [platform, versions] : catalog.platforms) {
    if (!Identifier(platform) || versions.empty()) return false;
    std::set<unsigned> unique;
    for (auto version : versions) {
      auto release = update_lab::FindRelease(catalog, version);
      if (!release || !unique.insert(version).second ||
          !ids.count(update_lab::ExeId(platform, release->executable))) return false;
    }
  }
  for (auto const& [release, executables] : catalog.compatible_executables)
    if (!releases.count(release) || executables.empty()) return false;
  return true;
}
bool Extends(update_lab::Catalog const& next, update_lab::Catalog const& old) {
  for (auto const& file : old.components) {
    auto existing = update_lab::FindComponent(next, file.id);
    if (!existing || existing->path != file.path || existing->size != file.size) return false;
  }
  for (auto const& release : old.releases) {
    auto existing = update_lab::FindRelease(next, release.id);
    if (!existing || update_lab::Encode(*existing) != update_lab::Encode(release)) return false;
  }
  for (auto const& [platform, versions] : old.platforms) {
    auto found = next.platforms.find(platform);
    if (found == next.platforms.end()) return false;
    for (auto version : versions)
      if (std::find(found->second.begin(), found->second.end(), version) == found->second.end()) return false;
  }
  for (auto const& [release, executables] : old.compatible_executables) {
    auto found = next.compatible_executables.find(release);
    if (found == next.compatible_executables.end() || found->second != executables) return false;
  }
  return next.generation >= old.generation;
}
bool Publications(fs::path const& store, std::vector<std::pair<std::string, Bytes>>& out) {
  std::error_code error;
  auto directory = store / "publications";
  bool exists = fs::exists(directory, error);
  if (error || !Safe(store, "publications")) return false;
  if (!exists) return true;
  fs::directory_iterator item{directory, error}, end;
  for (; !error && item != end; item.increment(error)) {
    auto id = item->path().filename().string();
    if (!Identifier(id) || !Safe(store, fs::path{"publications"} / id / "catalog.bin")) return false;
    std::optional<Bytes> bytes;
    if (!Read(item->path() / "catalog.bin", bytes)) return false;
    if (bytes) out.emplace_back(std::move(id), std::move(*bytes));
    if (out.size() > 1024) return false;
  }
  return !error;
}
bool SelectionRecords(fs::path const& store, Bytes const& catalog, std::string& id,
                      std::optional<std::uint64_t>& unused) {
  for (std::uint64_t n = 0; n < 4096; ++n) {
    auto path = fs::path{"selections"} / std::to_string(n);
    if (!Safe(store, path)) return false;
    std::optional<Bytes> record;
    if (!Read(store / path, record, artifact_chunk + 128)) return false;
    if (!record) { unused = n; return true; }
    Reader in{*record}; auto name = in.Text(64); auto bytes = in.Blob(artifact_chunk);
    if (!in.Done() || !Identifier(name)) return false;
    if (!catalog.empty() && bytes == catalog) id = name;
  }
  return true;
}
bool ChannelCatalog(fs::path const& store, Bytes const& selected, Bytes& bytes) {
  update_lab::Catalog result;
  if (!CatalogValid(selected, result)) return false;
  std::vector<std::pair<std::string, Bytes>> publications;
  if (!Publications(store, publications)) return false;
  std::sort(publications.begin(), publications.end());
  for (auto const& [id, raw] : publications) {
    update_lab::Catalog history;
    if (!CatalogValid(raw, history)) return false;
    result.generation = std::max(result.generation, history.generation);
    for (auto const& file : history.components)
      if (!update_lab::FindComponent(result, file.id)) result.components.push_back(file);
    for (auto const& release : history.releases)
      if (!update_lab::FindRelease(result, release.id)) result.releases.push_back(release);
    for (auto const& [release, executables] : history.compatible_executables)
      result.compatible_executables.emplace(release, executables);
  }
  // Availability comes from the selected channel snapshot. Historical releases,
  // components and reverse deltas remain resolvable by already installed clients.
  bytes = update_lab::Encode(result);
  return bytes.size() <= artifact_chunk;
}
bool Selected(fs::path const& store, std::string const& channel,
              std::string& id, Bytes& catalog) {
  auto path = ChannelPath(channel);
  if (!Safe(store, path)) return false;
  std::optional<Bytes> current;
  if (!Read(store / path, current)) return false;
  if (!current) return true;
  catalog = std::move(*current);
  std::vector<std::pair<std::string, Bytes>> publications;
  if (!Publications(store, publications)) return false;
  for (auto const& [name, bytes] : publications) if (bytes == catalog) { id = name; break; }
  if (id.empty()) {
    std::optional<std::uint64_t> unused;
    if (!SelectionRecords(store, catalog, id, unused)) return false;
  }
  return true; // Empty ID explicitly identifies a pre-RPC/SSH catalog.
}
}
bool ReadDistributionProvisioning(fs::path const& config, std::map<std::string, DistributionProvision>& stores,
                                 std::string& error) {
  auto fail = [&](char const* message) { error = message; return false; };
  struct stat status{};
  if (!config.is_absolute() || lstat(config.c_str(), &status) != 0 || !S_ISREG(status.st_mode) ||
      (status.st_uid != 0 && status.st_uid != geteuid()) || (status.st_mode & 0022))
    return fail("Distribution app configuration must be an absolute protected operator-owned file");
  std::ifstream input{config};
  if (!input) return fail("Distribution app configuration unavailable");
  std::map<std::string, DistributionProvision> parsed;
  std::string line;
  while (std::getline(input, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line.front() == '#') continue;
    auto equal = line.find('=');
    if (equal == line.npos || line.size() > 4096 || parsed.size() >= 128)
      return fail("Invalid distribution app configuration");
    auto app = line.substr(0, equal);
    auto separator = line.find('|', equal + 1);
    if (separator == line.npos) return fail("Provisioning requires an explicit workspace creator");
    auto creator = line.substr(equal + 1, separator - equal - 1);
    auto at = creator.find('@');
    if (at == creator.npos || !at || at + 1 == creator.size() || creator.size() > 254 ||
        creator == "test" || !std::all_of(creator.begin(), creator.end(), [](unsigned char c) { return c > 32 && c < 127 && c != '|'; }))
      return fail("Invalid provisioned workspace creator");
    fs::path path{line.substr(separator + 1)};
    if (!update_lab::ValidAppId(app) || app == "console" || parsed.count(app) ||
        !path.is_absolute() || path.filename() != "app-" + app)
      return fail("Invalid provisioned application/path");
    std::error_code io;
    auto canonical = fs::canonical(path, io);
    if (io || !fs::is_directory(canonical, io) || io || canonical != path.lexically_normal())
      return fail("Provisioned application directory must exist without symlink traversal");
    for (auto const& [name, provision] : parsed) {
      auto const& other = provision.store;
      auto a = canonical.lexically_relative(other), b = other.lexically_relative(canonical);
      if ((!a.empty() && *a.begin() != "..") || (!b.empty() && *b.begin() != ".."))
        return fail("Provisioned application directories must not overlap");
    }
    parsed.emplace(std::move(app), DistributionProvision{std::move(creator), std::move(canonical)});
  }
  if (!input.eof()) return fail("Distribution app configuration read failed");
  stores = std::move(parsed); return true;
}
bool DistributionWorkspaceMatches(fs::path const& authority, std::string const& app,
                                  std::string const& expected_creator) {
  std::optional<Bytes> record;
  if (!Read(authority / "apps" / app / "audit/workspace-created", record, 1024) || !record) return false;
  Reader in{*record}; auto created = in.Number(); auto creator = in.Text(254); auto operation = in.Text(64);
  return in.Done() && created && creator == expected_creator && operation == "create application";
}
bool IsDistributionCommand(unsigned command) { return command >= DistributionBegin && command <= DistributionManifest; }
EditorAccountResult HandleDistributionCommand(unsigned command, std::string const& app,
    std::string const& email, std::string const& uid, std::string const& role,
    Reader& request, fs::path const& store) {
  if (store.empty()) return Reject("This application is not provisioned for distribution publishing");
  if (!update_lab::ValidAppId(app) || app == "console" || email.empty() || email == "test" ||
      !Identifier(uid) || (role != "owner" && role != "developer" && role != "viewer"))
    return Reject("A real application account is required");
  if (command != DistributionManifest && role != "owner" && role != "developer")
    return Reject("Publishing requires developer access");
  std::error_code error;
  if (!store.is_absolute() || store.filename() != "app-" + app) return Reject("Invalid provisioned app store");
  if (!Safe(store, "publisher.lock")) return Reject("Unsafe distribution lock");
  update_lab::FileLock lock{store / "publisher.lock"};
  if (!lock.acquired()) return Reject("Another publisher owns this application store");
  EditorAccountResult result{true, {}, {}};
  if (command == DistributionManifest || command == DistributionSelect) {
    auto channel = request.Text(16);
    if (!Channel(channel)) return Reject("Invalid distribution channel");
    std::string current; Bytes active;
    if (!Selected(store, channel, current, active)) return Reject("Channel storage unavailable");
    if (command == DistributionManifest) {
      if (!request.Done()) return Reject("Invalid manifest request");
      result.payload.Text(current); result.payload.Blob(active); return result;
    }
    auto expected = request.Text(64), next = request.Text(64);
    if (!request.Done() || !Identifier(next) || expected != current) return Reject("Channel changed; inspect its manifest before retrying");
    auto source = fs::path{"publications"} / next / "catalog.bin";
    std::optional<Bytes> bytes;
    if (!Safe(store, source) || !Read(store / source, bytes) || !bytes) return Reject("Publication unavailable");
    Bytes selection;
    if (!ChannelCatalog(store, *bytes, selection)) return Reject("Invalid publication history");
    update_lab::Catalog selected;
    if (!CatalogValid(selection, selected)) return Reject("Invalid selected catalog");
    for (auto const& component : selected.components) {
      if (!Safe(store, component.path)) return Reject("Unsafe selected component");
      auto size = fs::file_size(store / component.path, error);
      if (error || size != component.size) return Reject("Selected component is unavailable");
    }
    std::string recorded; std::optional<std::uint64_t> unused;
    if (!SelectionRecords(store, selection, recorded, unused)) return Reject("Channel history unavailable");
    if (recorded.empty()) {
      if (!unused) return Reject("Channel history capacity reached");
      Writer record; record.Text(next); record.Blob(selection);
      auto path = fs::path{"selections"} / std::to_string(*unused);
      if (!update_lab::AtomicWrite(store / path, record.bytes)) return Reject("Channel history write failed");
    } else if (recorded != next) return Reject("Ambiguous channel selection");
    if (!PublicWrite(store, ChannelPath(channel), selection))
      return Reject("Channel promotion failed");
    result.payload.Text(next); return result;
  }
  auto publication = request.Text(64);
  if (!Identifier(publication) || publication == "none") return Reject("Invalid or reserved publication ID");
  auto staging = fs::path{"publication-uploads"} / uid / publication;
  auto destination = fs::path{"publications"} / publication / "catalog.bin";
  if (!Safe(store, staging) || !Safe(store, destination)) return Reject("Unsafe publication path");
  if (!Safe(store, staging / "owner") || !Safe(store, staging / "descriptor")) return Reject("Unsafe upload metadata");
  Writer owner; owner.Text(email);
  std::optional<Bytes> saved_owner;
  if (!Read(store / staging / "owner", saved_owner) || (saved_owner && *saved_owner != owner.bytes))
    return Reject("Upload belongs to another account");
  if (command == DistributionBegin) {
    auto metadata = request.Blob(artifact_chunk);
    std::vector<DistributionFile> files;
    if (!request.Done() || !DecodeDistributionFiles(metadata, files)) return Reject("Invalid upload descriptor");
    std::optional<Bytes> old;
    if (!Read(store / staging / "descriptor", old) || (old && *old != metadata)) return Reject("Different upload already started");
    if (!saved_owner && !update_lab::AtomicWrite(store / staging / "owner", owner.bytes)) return Reject("Upload owner write failed");
    if (!old && !update_lab::AtomicWrite(store / staging / "descriptor", metadata)) return Reject("Upload descriptor write failed");
    result.payload.Number(files.size());
    for (auto const& file : files) {
      auto path = staging / "files" / file.path;
      if (!Safe(store, path)) return Reject("Unsafe upload file");
      auto exists = fs::exists(store / path, error);
      auto size = exists && !error ? fs::file_size(store / path, error) : 0;
      if (error || size > file.size) return Reject("Invalid stored upload offset");
      result.payload.Number(size);
    }
    return result;
  }
  if (!saved_owner) return Reject("Start this upload first");
  std::optional<Bytes> metadata;
  std::vector<DistributionFile> files;
  if (!Read(store / staging / "descriptor", metadata) || !metadata || !DecodeDistributionFiles(*metadata, files))
    return Reject("Start this upload first");
  if (command == DistributionChunk) {
    auto path = request.Text(256); auto offset = request.Number(); auto chunk = request.Blob(artifact_chunk);
    auto file = std::find_if(files.begin(), files.end(), [&](auto const& f) { return f.path == path; });
    if (!request.Done() || file == files.end() || chunk.empty() || offset > file->size || chunk.size() > file->size - offset)
      return Reject("Invalid distribution chunk");
    auto relative_file = staging / "files" / path;
    if (!Safe(store, relative_file)) return Reject("Unsafe upload file");
    auto target = store / relative_file;
    bool exists = fs::exists(target, error);
    auto size = exists && !error ? fs::file_size(target, error) : 0;
    if (error) return Reject("Upload read failed");
    if (offset == size) {
      if (!Append(target, chunk)) return Reject("Upload write failed");
    } else {
      if (offset > size || chunk.size() > size - offset) return Reject("Invalid upload offset");
      std::ifstream input{target, std::ios::binary};
      Bytes saved(chunk.size()); input.seekg(static_cast<std::streamoff>(offset));
      input.read(reinterpret_cast<char*>(saved.data()), static_cast<std::streamsize>(saved.size()));
      if (!input || saved != chunk) return Reject("Upload retry differs");
    }
    result.payload.Number(offset + chunk.size()); return result;
  }
  if (command != DistributionCommit || !request.Done()) return Reject("Invalid publication request");
  Bytes catalog_bytes;
  if (!Safe(store, staging / "files/catalog.bin") ||
      !update_lab::ReadFile(store / staging / "files/catalog.bin", catalog_bytes, artifact_chunk))
    return Reject("Upload catalog first");
  update_lab::Catalog catalog;
  if (!CatalogValid(catalog_bytes, catalog)) return Reject("Invalid native distribution catalog");
  std::vector<std::pair<std::string, Bytes>> publications;
  if (!Publications(store, publications)) return Reject("Publication storage unavailable");
  for (auto const& [id, bytes] : publications) {
    if (id == publication) {
      if (bytes != catalog_bytes) return Reject("Publication ID is immutable");
      result.payload.Text(publication); return result;
    }
    update_lab::Catalog old;
    if (bytes == catalog_bytes) return Reject("This catalog already has a publication ID");
    if (!CatalogValid(bytes, old) || !Extends(catalog, old)) return Reject("New publication removes or changes an immutable release; use channel rollback instead");
  }
  // Also preserve a store populated by the existing SSH publisher.
  std::optional<Bytes> current;
  if (!Safe(store, "catalog.bin") || !Read(store / "catalog.bin", current)) return Reject("Current catalog unavailable");
  if (current) {
    update_lab::Catalog old;
    if (!CatalogValid(*current, old) || !Extends(catalog, old)) return Reject("New publication changes existing store metadata");
  }
  for (auto const& component : catalog.components) {
    auto file = std::find_if(files.begin(), files.end(), [&](auto const& f) { return f.path == component.path; });
    if (file == files.end() || file->size != component.size) return Reject("Catalog component missing from upload");
  }
  // Preflight every file, including immutable collisions, before writing any final file.
  for (auto const& file : files) {
    if (!Safe(store, staging / "files" / file.path) || !Safe(store, file.path)) return Reject("Unsafe publication file");
    Bytes bytes; std::optional<Bytes> old;
    if (!update_lab::ReadFile(store / staging / "files" / file.path, bytes) || bytes.size() != file.size)
      return Reject("Publication upload is incomplete");
    if (file.path != "catalog.bin" && (!Read(store / file.path, old, update_lab::kMaxBlobSize) || (old && *old != bytes)))
      return Reject("Published file is immutable");
  }
  for (auto const& file : files) {
    if (file.path == "catalog.bin") continue;
    Bytes bytes;
    if (!update_lab::ReadFile(store / staging / "files" / file.path, bytes) ||
        !Immutable(store / file.path, bytes) || !PublicRead(store, store / file.path))
      return Reject("Publication file write failed");
  }
  // Snapshot last. Channel visibility changes only through the separate CAS command.
  if (!Immutable(store / destination, catalog_bytes)) return Reject("Publication manifest write failed");
  result.payload.Text(publication); return result;
}
}
