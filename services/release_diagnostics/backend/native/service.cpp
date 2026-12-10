#include "service.h"
#include "editor_google.h"
#include "editor_access.h"
#include "editor_diagnostics.h"
#include "google_provision.h"
#include "provider_grants.h"
#include "distribution.h"
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <set>
#include <stdexcept>

namespace note {
namespace {
constexpr std::size_t record_limit = 2 * 1024 * 1024;
constexpr std::uint64_t artifact_limit = 128ULL * 1024 * 1024;
constexpr unsigned hash_size = 32;
using Clock = std::chrono::system_clock;
std::uint64_t Now() {
  return std::chrono::duration_cast<std::chrono::seconds>(Clock::now().time_since_epoch()).count();
}
std::string Hex(std::span<std::uint8_t const> bytes) {
  constexpr std::string_view digits = "0123456789abcdef";
  std::string result;
  for (auto byte : bytes) { result += digits[byte >> 4]; result += digits[byte & 15]; }
  return result;
}
Bytes Random(unsigned count) {
  Bytes bytes(count);
  if (RAND_bytes(bytes.data(), count) != 1) throw std::runtime_error("Random generator unavailable");
  return bytes;
}
std::string Digest(std::string_view text) {
  Bytes digest(hash_size);
  if (!EVP_Digest(text.data(), text.size(), digest.data(), nullptr, EVP_sha256(), nullptr))
    throw std::runtime_error("Hash unavailable");
  return Hex(digest);
}
Bytes Password(std::string const& password, Bytes const& salt) {
  Bytes hash(hash_size);
  if (!PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()), salt.data(),
                        static_cast<int>(salt.size()), 600000, EVP_sha256(), hash_size, hash.data()))
    throw std::runtime_error("Password verifier unavailable");
  return hash;
}
bool Email(std::string const& value) {
  auto at = value.find('@');
  return at != value.npos && at > 0 && at + 1 < value.size() && at == value.rfind('@') &&
      std::all_of(value.begin(), value.end(), [](unsigned char c) { return c > 32 && c < 127; });
}
bool Platform(std::string const& value) { return value == "windows" || value == "android"; }
bool DiagnosticsPlatform(std::string const& value) {
  return Platform(value) || value == "linux" || value == "web" ||
      value == "macos" || value == "ios";
}
bool DiagnosticsGeneration(std::string_view value) {
  if (value.size() != 36) return false;
  for (std::size_t i = 0; i < value.size(); ++i) {
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (value[i] != '-') return false;
    } else if ((value[i] < '0' || value[i] > '9') && (value[i] < 'a' || value[i] > 'f')) return false;
  }
  return true;
}
bool TelemetryBuildId(std::string_view value) {
  return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == value.npos;
}
bool Channel(std::string const& value) { return value == "beta" || value == "stable"; }
std::optional<Bytes> Load(fs::path const& path, std::size_t max = record_limit) {
  if (!fs::exists(path)) return {};
  Bytes bytes;
  if (!update_lab::ReadFile(path, bytes, max)) throw std::runtime_error("Storage read failed");
  return bytes;
}
void Write(fs::path const& path, Bytes const& bytes) {
  if (!update_lab::AtomicWrite(path, bytes)) throw std::runtime_error("Storage write failed");
}
struct Failure { std::string message; };
void Require(bool condition, std::string message) {
  if (!condition) throw Failure{std::move(message)};
}
struct NoteRecord {
  Bytes snapshot;
  std::map<std::string, std::uint64_t> applied;
};
NoteRecord ParseNote(Bytes const& bytes) {
  Reader reader{bytes};
  auto schema = reader.Number();
  auto snapshot = reader.Blob(96 * 1024);
  auto count = reader.Number();
  NoteRecord result{std::move(snapshot), {}};
  Require(count <= 1024, "Invalid stored Shared Node");
  for (std::uint64_t i = 0; i < count; ++i) {
    auto uid = reader.Text(36);
    auto sequence = reader.Number();
    result.applied.emplace(std::move(uid), sequence);
  }
  Require(reader.Done() && schema == 1, "Invalid stored Shared Node");
  return result;
}
Bytes EncodeNote(NoteRecord const& document) {
  Writer output;
  output.Number(1);
  output.Blob(document.snapshot); output.Number(document.applied.size());
  for (auto const& [uid, sequence] : document.applied) { output.Text(uid); output.Number(sequence); }
  return std::move(output.bytes);
}
}

struct Service::Private {
  fs::path root;
  fs::path diagnostics;
  std::map<std::string, DistributionProvision> distribution;
  fs::path enrollment_mirror;
  std::vector<fs::path> replicas;
  std::string bootstrap_user, startup_error;
  std::map<std::string, std::pair<std::uint64_t, unsigned>> auth_limits;

  fs::path User(std::string const& email) const { return fs::path{"accounts"} / Digest(email); }
  fs::path App(std::string const& app) const { return fs::path{"apps"} / app; }
  void Save(fs::path const& path, Bytes const& bytes) const {
    // The primary is authoritative. Readers see the new record only after
    // every configured copy has received its complete atomic replacement.
    for (auto const& replica : replicas) Write(replica / path, bytes);
    Write(root / path, bytes);
  }
  bool SaveAccount(fs::path const& path, Bytes const& bytes) const {
    auto write = [&](fs::path const& destination) {
      if (!update_lab::AtomicWrite(destination, bytes)) return false;
      std::error_code error;
      fs::permissions(destination, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, error);
      return !error;
    };
    for (auto const& replica : replicas) if (!write(replica / path)) return false;
    return write(root / path);
  }
  std::optional<std::string> CheckedSession(std::string const& app, std::string const& email,
                                             std::string const& uid) const {
    Bytes random(32), digest(32);
    if (RAND_bytes(random.data(), static_cast<int>(random.size())) != 1) return {};
    auto token = Hex(random);
    if (!EVP_Digest(token.data(), token.size(), digest.data(), nullptr, EVP_sha256(), nullptr)) return {};
    Writer payload;
    payload.Text(email); payload.Text(uid); payload.Text(app); payload.Number(Now() + 30 * 24 * 3600);
    if (!SaveAccount(fs::path{"sessions"} / Hex(digest), payload.bytes)) return {};
    return token;
  }
  void MirrorEnrollment(fs::path const& relative, Bytes const& bytes) const {
    if (enrollment_mirror.empty()) return;
    auto path = enrollment_mirror / relative;
    Write(path, bytes);
    fs::permissions(path, fs::perms::owner_read | fs::perms::owner_write | fs::perms::group_read);
    for (auto directory = path.parent_path(); directory != enrollment_mirror; directory = directory.parent_path())
      fs::permissions(directory, fs::perms::owner_all | fs::perms::group_read |
          fs::perms::group_exec | fs::perms::set_gid);
  }
  Bytes Account(std::string const& password) {
    auto salt = Random(24);
    Writer data;
    data.Blob(salt); data.Blob(Password(password, salt));
    return std::move(data.bytes);
  }
  std::string Session(std::string const& app, std::string const& email, std::string const& uid) {
    auto token = Hex(Random(32));
    Writer payload;
    payload.Text(email); payload.Text(uid); payload.Text(app);
    payload.Number(Now() + 30 * 24 * 3600);
    Save(fs::path{"sessions"} / Digest(token), payload.bytes);
    return token;
  }
  std::string Identity(Reader& request, std::string const& uid, std::string const& app) {
    auto token = request.Text(64);
    auto saved = token.size() == 64 ? Load(root / "sessions" / Digest(token)) : std::nullopt;
    Require(saved.has_value(), "Sign in required");
    Reader session{*saved};
    auto email = session.Text(254);
    auto source = session.Text(36);
    auto scope = session.Text(64);
    auto expiry = session.Number();
    Require(session.Done() && source == uid && scope == app && expiry >= Now(), "Sign in required");
    Require(email != "test" || (app == "simplenote" && std::getenv("SIMPLENOTE_TEST_ADMIN")),
            "Sign in required");
    return email;
  }
  std::string Role(std::string const& app, std::string const& email) const {
    auto saved = Load(root / App(app) / "roles" / Digest(email));
    if (!saved) return {};
    Reader role{*saved};
    return role.Text(16);
  }
  void SetRole(std::string const& app, std::string const& email, std::string_view role) const {
    Writer data;
    data.Text(role);
    Save(App(app) / "roles" / Digest(email), data.bytes);
  }
  bool CreateWorkspace(std::string const& app, std::string const& owner) const {
    std::error_code error;
    bool exists = fs::exists(root / App(app), error);
    if (error || exists) return false;
    Writer role; role.Text("owner");
    Writer audit; audit.Number(Now()); audit.Text(owner); audit.Text("create application");
    return SaveAccount(App(app) / "roles" / Digest(owner), role.bytes) &&
        SaveAccount(App(app) / "audit/workspace-created", audit.bytes) &&
        SaveAccount(App(app) / "enabled", Bytes{1});
  }
  void Audit(std::string const& app, std::string const& identity, std::string_view action) const {
    Writer record;
    record.Number(Now()); record.Text(identity); record.Text(action);
    Save(App(app) / "audit" / (std::to_string(Now()) + "-" + Hex(Random(12))), record.bytes);
  }
  fs::path Release(std::string const& app, std::string const& platform, std::string const& version) const {
    return App(app) / "releases" / platform / version;
  }
  Writer Run(std::string const& uid, Frame const& frame) {
    Reader request{frame.payload};
    Writer response;
    auto app = request.Text(64);
    auto command = frame.kind;
    Require(Identifier(app), "Invalid application ID");
    if (command == Register || command == Login) {
      auto email = request.Text(254);
      auto password = request.Text(256);
      if (request.Done() && app == "simplenote" && command == Login &&
          std::getenv("SIMPLENOTE_TEST_ADMIN")) {
        // Keep all prototype visitors in one scoped session identity.
        SetRole(app, "test", "owner");
        response.Text(Session(app, "test", uid));
        return response;
      }
      Require(request.Done() && Email(email) && !password.empty(), "Invalid email or password");
      Require(app == "console" ? command == Login : fs::exists(root / App(app) / "enabled"),
              "Application unavailable");
      auto now = Now();
      if (auth_limits.size() > 4096)
        std::erase_if(auth_limits, [=](auto const& pair) { return pair.second.first + 60 < now; });
      Require(auth_limits.size() < 8192, "Try again later");
      auto rate_limit = [&](std::string key, unsigned limit) {
        auto& [start, used] = auth_limits[std::move(key)];
        if (now - start > 60) { start = now; used = 0; }
        Require(used++ < limit, "Try again later");
      };
      rate_limit(uid, 10);
      rate_limit(email, 15);
      auto path = User(email);
      auto saved = Load(root / path);
      if (command == Register && !saved) {
        Require(password.size() >= 10, "Use at least 10 characters");
        Save(path, Account(password));
      } else {
        // Own the buffer for the entire parser lifetime.
        Bytes durable = saved.value_or(Bytes{});
        Reader verifier{durable};
        auto salt = verifier.Blob(24); auto expected = verifier.Blob(hash_size);
        if (salt.empty()) salt.resize(24);
        auto actual = Password(password, salt);
        Require(verifier.Done() && expected.size() == actual.size() &&
                CRYPTO_memcmp(expected.data(), actual.data(), actual.size()) == 0,
                "Invalid email or password");
      }
      response.Text(Session(app, email, uid));
      return response;
    }
    if (command == GooglePublicConfig || command == RegistrationPublicConfig) {
      auto type = command == GooglePublicConfig && !request.Done() ? request.Text(16) : std::string{"desktop"};
      Require(app != "console" && request.Done() && fs::exists(root / App(app) / "enabled"), "Application unavailable");
      auto result = command == GooglePublicConfig ? PublicGoogleProvider(root, app, type) : PublicRegistrationProvider(root, app);
      Require(result.ok, result.error);
      return std::move(result.payload);
    }
    if (command == GoogleChallenge || command == GoogleFinish) {
      Require(app != "console" && fs::exists(root / App(app) / "enabled"),
              "Application unavailable");
      auto mode = request.Number();
      Require(mode <= 1, "Invalid Google operation");
      auto linked = mode == 1 ? Identity(request, uid, app) : std::string{};
      auto type = command == GoogleChallenge ? (!request.Done() ? request.Text(16) : std::string{"desktop"}) : GoogleProofClientType(root, app, request);
      auto result = HandleGoogleAccountCommand(command, static_cast<unsigned>(mode), app,
          linked, uid, frame.request, request, root,
          [this](auto const& path, auto const& data) { return SaveAccount(path, data); },
          [this, &app, &uid](auto const& account) { return CheckedSession(app, account, uid); },
          ProductionGoogleAccountConfig(root, app,
              [this](auto const& path, auto const& data) { return SaveAccount(path, data); }, type));
      Require(result.ok, result.error);
      return std::move(result.payload);
    }
    auto email = Identity(request, uid, app);
    auto application = App(app);
    if (command == CreateApp) {
      auto name = request.Text(64);
      Require(request.Done() && app == "console" && email == bootstrap_user && Identifier(name) &&
              name != "console", "Permission denied");
      if (fs::exists(root / App(name) / "enabled")) {
        Require(Role(name, email) == "owner", "Application ID already used");
      } else {
        Require(CreateWorkspace(name, email), "Could not create application workspace");
      }
      return response;
    }
    Require(fs::exists(root / application / "enabled"), "Application unavailable");
    if (IsDistributionCommand(command)) {
      auto configured = distribution.find(app);
      Require(configured != distribution.end() && DistributionWorkspaceMatches(root, app, configured->second.creator),
              "This authority workspace is not provisioned for distribution publishing");
      auto result = HandleDistributionCommand(command, app, email, uid, Role(app, email), request, configured->second.store);
      Require(result.ok, result.error);
      if (command != DistributionManifest) Audit(app, email, "distribution operation " + std::to_string(command));
      return std::move(result.payload);
    }
    if (command == EditorWakeGrant) {
      auto result = HandleEditorWakeGrant(app, email, uid, Role(app, email), request, root,
          [this](auto const& path, auto const& bytes) { return SaveAccount(path, bytes); });
      Require(result.ok, result.error);
      return std::move(result.payload);
    }
    if (command == ProviderGrant || command == ProviderPublicKey) {
      auto result = HandleProviderGrant(command, app, email, uid, Role(app, email), request, root,
          [this](auto const& path, auto const& bytes) { return SaveAccount(path, bytes); });
      Require(result.ok, result.error);
      return std::move(result.payload);
    }
    if (IsProviderProvisionCommand(command)) {
      auto result = HandleProviderProvision(command, app, email, Role(app, email), request, root,
          [this](auto const& path, auto const& bytes) { return SaveAccount(path, bytes); });
      Require(result.ok, result.error);
      return std::move(result.payload);
    }
    if (IsEditorAccountCommand(command)) {
      Require(email != "test", "A real authenticated account is required");
      auto result = HandleEditorAccountCommand(command, app, email, uid, request, root,
          [this](auto const& path, auto const& bytes) { return SaveAccount(path, bytes); });
      Require(result.ok, result.error);
      return std::move(result.payload);
    }
    if (IsEditorDiagnosticCommand(command)) {
      auto result = HandleEditorDiagnosticCommand(command, app, email, uid, Role(app, email),
          request, root, [this](auto const& path, auto const& bytes) { return SaveAccount(path, bytes); });
      Require(result.ok, result.error);
      return std::move(result.payload);
    }
    if (command == Sync) {
      auto revision = request.Number();
      auto sequence = request.Number();
      auto base = request.Text(text_limit);
      auto draft = request.Text(text_limit);
      Require(request.Done() && Utf8(base) && Utf8(draft), "Invalid document change");
      auto path = application / "documents" / Digest(email);
      NoteRecord record;
      if (auto saved = Load(root / path)) record = ParseNote(*saved);
      if (sequence && (!record.applied.contains(uid) || sequence > record.applied.at(uid))) {
        DocumentValue current;
        Require(DecodeDocument(record.snapshot, current), "Shared Node unavailable");
        Require(revision <= current.revision && (revision != current.revision || base == current.text),
                "Invalid base revision");
        auto next = Merge(base, draft, current.text);
        Require(next.size() <= text_limit, "Combined document exceeds limit");
        Bytes updated;
        Require(UpdateDocument(record.snapshot, next, updated), "Shared Node update failed");
        Require(record.applied.size() < 1024 || record.applied.contains(uid), "Device limit reached");
        record.applied[uid] = sequence;
        record.snapshot = std::move(updated);
        Save(path, EncodeNote(record));
      }
      response.Blob(record.snapshot);
      return response;
    }
    if (command == Profile) {
      auto update = request.Number();
      auto bytes = request.Blob(4096);
      Require(request.Done() && update <= 1, "Invalid profile");
      auto path = application / "profiles" / Digest(email);
      if (update) Save(path, bytes);
      response.Blob(Load(root / path).value_or(Bytes{}));
      return response;
    }
    if (command == RecordInstall) {
      auto platform = request.Text(16), version = request.Text(64);
      std::string product, commit, build_id;
      if (!request.Done()) { product = request.Text(256); commit = request.Text(256); }
      if (!request.Done()) build_id = request.Text(64);
      Require(request.Done() && (build_id.empty() || TelemetryBuildId(build_id)) && DiagnosticsPlatform(platform) && Identifier(version), "Invalid installation");
      if (!product.empty() || !commit.empty()) {
        Require(email != "test", "A real authenticated account is required");
        auto declared = Load(root / application / "telemetry-builds" / platform / version);
        Require(declared.has_value(), "Telemetry build is not declared by the publisher");
        Reader build{*declared};
        auto schema = build.Number();
        bool match = !product.empty() && !commit.empty() && (schema == 1 || schema == 2) &&
                build.Text(64) == app && build.Text(16) == platform &&
                build.Text(64) == version && build.Text(256) == product && build.Text(256) == commit;
        auto declared_epoch = schema == 2 ? build.Text(64) : std::string{};
        Require(match && build.Done() && declared_epoch == build_id, "Telemetry build does not match this release epoch");
        Writer enrollment;
        enrollment.Number(build_id.empty() ? 1 : 2); enrollment.Text(app); enrollment.Text(platform);
        enrollment.Text(version); enrollment.Text(product); enrollment.Text(uid);
        enrollment.Text(commit); if (!build_id.empty()) enrollment.Text(build_id); enrollment.Number(Now());
        auto binding = fs::path{app} / "telemetry-bindings" / platform / version / uid;
        Save(fs::path{"apps"} / binding, enrollment.bytes);
        MirrorEnrollment(binding, enrollment.bytes);
      }
      Writer install;
      install.Text(platform); install.Text(version); install.Number(Now());
      Save(application / "installations" / uid, install.bytes);
      return response;
    }
    if (command == Latest || command == Download) {
      auto platform = request.Text(16), channel = request.Text(16);
      Require(Platform(platform) && Channel(channel), "Invalid release channel");
      auto selected = Load(root / application / "channels" / platform / channel);
      Require(selected.has_value(), "No published release");
      Reader channel_state{*selected};
      auto version = channel_state.Text(64);
      Require(channel_state.Done() && Identifier(version), "Invalid channel state");
      auto release = Release(app, platform, version);
      auto manifest = Load(root / release / "manifest");
      Require(manifest.has_value(), "Release unavailable");
      if (command == Latest) {
        Require(request.Done(), "Invalid release request");
        response.Text(version);
        response.Blob(*manifest);
      } else {
        auto requested = request.Text(64);
        auto offset = request.Number();
        Require(request.Done() && requested == version, "Channel changed, restart download");
        auto file_size = fs::file_size(root / release / "artifact");
        Require(offset < file_size, "Invalid artifact offset");
        std::ifstream file{root / release / "artifact", std::ios::binary};
        Bytes bytes(static_cast<std::size_t>(std::min<std::uint64_t>(file_size - offset, artifact_chunk)));
        file.seekg(offset);
        file.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
        Require(bool(file), "Artifact read failed");
        response.Blob(bytes);
      }
      return response;
    }
    auto role = Role(app, email);
    Require(!role.empty(), "Permission denied");
    if (command == DeclareTelemetryBuild) {
      Require(email != "test", "A real authenticated account is required");
      auto platform = request.Text(16), version = request.Text(64);
      auto product = request.Text(256), commit = request.Text(256);
      auto build_id = !request.Done() ? request.Text(64) : std::string{};
      Require(request.Done() && (build_id.empty() || TelemetryBuildId(build_id)) && DiagnosticsPlatform(platform) && Identifier(version) &&
              !product.empty() && !commit.empty() &&
              (role == "owner" || role == "developer"), "Invalid telemetry build or permission denied");
      Writer declaration;
      declaration.Number(build_id.empty() ? 1 : 2); declaration.Text(app); declaration.Text(platform);
      declaration.Text(version); declaration.Text(product); declaration.Text(commit);
      if (!build_id.empty()) declaration.Text(build_id);
      auto path = application / "telemetry-builds" / platform / version;
      auto previous = Load(root / path);
      Require(!previous || *previous == declaration.bytes, "Telemetry build already declared for this release");
      Save(path, declaration.bytes);
      MirrorEnrollment(fs::path{app} / "telemetry-builds" / platform / version, declaration.bytes);
      Audit(app, email, "declare telemetry build " + platform + "/" + version);
      return response;
    }
    if (command == DiagnosticsSummary || command == DiagnosticsDetails) {
      Require(email != "test", "A real authenticated account is required");
      auto platform = request.Text(16), version = request.Text(64);
      auto offset = command == DiagnosticsDetails ? request.Number() : 0;
      auto expected_generation = command == DiagnosticsDetails ? request.Text(36) : std::string{};
      Require(request.Done() && DiagnosticsPlatform(platform) && Identifier(version),
              "Invalid diagnostics scope");
      Require(command != DiagnosticsDetails || role == "owner" || role == "developer",
              "Detailed diagnostics require developer access");
      Require(!diagnostics.empty(), "Release diagnostics are not configured");
      auto path = diagnostics / app / platform / version /
          (command == DiagnosticsSummary ? "summary.json" : "details.snapshot");
      auto data = Load(path, command == DiagnosticsSummary ? 48 * 1024 : record_limit);
      Require(data.has_value(), "No explicitly attributed telemetry for this release");
      if (command == DiagnosticsSummary) {
        response.Text({reinterpret_cast<char const*>(data->data()), data->size()});
      } else {
        Require(data->size() >= 37 && (*data)[36] == '\n', "Invalid diagnostics snapshot");
        std::string generation{data->begin(), data->begin() + 36};
        Require(DiagnosticsGeneration(generation), "Invalid diagnostics generation");
        auto content = std::span{*data}.subspan(37);
        Require(offset <= content.size(), "Invalid diagnostics offset");
        Require((offset == 0 && expected_generation.empty()) || expected_generation == generation,
                "Diagnostics snapshot changed; restart the download");
        response.Text(generation);
        response.Number(content.size());
        response.Blob(content.subspan(offset).first(
            std::min<std::size_t>(content.size() - offset, artifact_chunk)));
      }
      return response;
    }
    if (command == Dashboard) {
      Require(request.Done(), "Invalid dashboard request");
      std::map<std::pair<std::string, std::string>, std::pair<unsigned, unsigned>> counts;
      auto installs = root / application / "installations";
      if (fs::is_directory(installs)) {
        for (auto const& entry : fs::directory_iterator(installs)) {
          if (entry.path().extension() == ".pending") continue;
          auto data = Load(entry.path());
          Reader install{*data};
          auto platform = install.Text(16), version = install.Text(64);
          auto seen = install.Number();
          if (!install.Done()) continue;
          auto& count = counts[{std::move(platform), std::move(version)}];
          ++count.first;
          if (seen + 30 * 24 * 3600 >= Now()) ++count.second;
        }
      }
      response.Text(role);
      response.Number(counts.size());
      for (auto const& [key, count] : counts) {
        response.Text(key.first); response.Text(key.second);
        response.Number(count.first); response.Number(count.second);
      }
      for (auto platform : {"windows", "android"}) for (auto channel : {"beta", "stable"}) {
        auto selected = Load(root / application / "channels" / platform / channel);
        response.Blob(selected.value_or(Bytes{}));
      }
      return response;
    }
    if (command == Grant) {
      auto target = request.Text(254), next_role = request.Text(16);
      Require(request.Done() && role == "owner" && Email(target) && target != email &&
              fs::exists(root / User(target)) &&
              (next_role == "owner" || next_role == "developer" || next_role == "viewer"),
              "Permission denied or invalid role");
      SetRole(app, target, next_role);
      Audit(app, email, "grant application role");
      return response;
    }
    Require(role == "owner" || role == "developer", "Permission denied");
    auto platform = request.Text(16), version = request.Text(64);
    Require(Platform(platform) && Identifier(version), "Invalid release");
    auto release = Release(app, platform, version);
    if (command == Promote) {
      auto channel = request.Text(16);
      Require(request.Done() && Channel(channel) && fs::exists(root / release / "manifest"),
              "Release unavailable");
      Writer data;
      data.Text(version);
      Save(application / "channels" / platform / channel, data.bytes);
      Audit(app, email, "promote " + platform + "/" + version + " to " + channel);
      return response;
    }
    auto upload = application / "uploads" / uid / platform / version;
    if (command == PublishBegin) {
      auto size = request.Number();
      auto expected = request.Text(64);
      auto schema = request.Number();
      Require(request.Done() && size && size <= artifact_limit && schema <= UINT32_MAX &&
              expected.size() == 64 && expected.find_first_not_of("0123456789abcdef") == expected.npos,
              "Invalid artifact metadata");
      Writer manifest;
      manifest.Number(size); manifest.Text(expected); manifest.Number(schema);
      if (auto final = Load(root / release / "manifest")) {
        Require(*final == manifest.bytes, "Release already exists");
        response.Number(size);
      } else {
        auto previous = Load(root / upload / "manifest");
        Require(!previous || *previous == manifest.bytes, "Different upload already started");
        Save(upload / "manifest", manifest.bytes);
        auto part = root / upload / "artifact";
        response.Number(fs::exists(part) ? fs::file_size(part) : 0);
      }
      return response;
    }
    if (command == PublishFinish && fs::exists(root / release / "manifest")) {
      Require(request.Done(), "Invalid release request");
      return response;
    }
    auto metadata = Load(root / upload / "manifest");
    Require(metadata.has_value(), "Start the upload first");
    Reader manifest{*metadata};
    auto size = manifest.Number();
    auto expected = manifest.Text(64);
    auto schema = manifest.Number();
    auto part = root / upload / "artifact";
    Require(manifest.Done() && schema <= UINT32_MAX, "Invalid upload metadata");
    if (command == PublishChunk) {
      auto offset = request.Number();
      auto chunk = request.Blob(artifact_chunk);
      Require(request.Done() && !chunk.empty() && offset <= size && chunk.size() <= size - offset,
              "Invalid artifact chunk");
      auto current = fs::exists(part) ? fs::file_size(part) : 0;
      if (offset == current) {
        std::ofstream output{part, std::ios::binary | std::ios::app};
        output.write(reinterpret_cast<char const*>(chunk.data()), chunk.size());
        output.close();
        Require(bool(output), "Upload write failed");
      } else {
        Require(offset < current && chunk.size() <= current - offset, "Invalid upload offset");
        std::ifstream input{part, std::ios::binary};
        Bytes saved(chunk.size());
        input.seekg(offset);
        input.read(reinterpret_cast<char*>(saved.data()), saved.size());
        Require(bool(input) && saved == chunk, "Upload chunk differs");
      }
      response.Number(offset + chunk.size());
      return response;
    }
    Require(command == PublishFinish && request.Done(), "Unknown command");
    auto artifact = Load(part, artifact_limit);
    Require(artifact && artifact->size() == size &&
            Digest({reinterpret_cast<char const*>(artifact->data()), artifact->size()}) == expected,
            "Artifact incomplete or digest incorrect");
    Save(release / "artifact", *artifact);
    Save(release / "manifest", *metadata);
    Audit(app, email, "publish " + platform + "/" + version);
    fs::remove_all(root / upload);
    return response;
  }
};

Service::Service(fs::path root, std::vector<fs::path> replicas, fs::path bootstrap,
                 fs::path diagnostics)
    : state_{std::make_unique<Private>()} {
  std::set<fs::path> locations;
  auto configure = [&](fs::path const& path) {
    fs::create_directories(path);
    auto canonical = fs::canonical(path);
    if (!locations.insert(canonical).second) throw std::runtime_error("Duplicate replica path");
    return canonical;
  };
  state_->root = configure(root);
  if (auto config = std::getenv("SIMPLENOTE_DISTRIBUTION_APPS_FILE")) {
    if (!ReadDistributionProvisioning(config, state_->distribution, state_->startup_error)) return;
  }
  if (auto mirror = std::getenv("SIMPLENOTE_TELEMETRY_ENROLLMENTS_DIR")) {
    if (!fs::is_directory(mirror)) throw std::runtime_error("Enrollment mirror directory is unavailable");
    state_->enrollment_mirror = fs::canonical(mirror);
    auto apps = state_->root / "apps";
    if (fs::is_directory(apps)) for (auto const& app : fs::directory_iterator(apps)) {
      if (!app.is_directory() || app.is_symlink() || !Identifier(app.path().filename().string())) continue;
      for (auto subtree : {"telemetry-builds", "telemetry-bindings"}) {
        auto source = app.path() / subtree;
        if (!fs::is_directory(source)) continue;
        for (auto const& record : fs::recursive_directory_iterator(source)) {
          if (!record.is_regular_file() || record.is_symlink() || record.path().extension() == ".pending") continue;
          state_->MirrorEnrollment(fs::relative(record.path(), apps), *Load(record.path(), 4096));
        }
      }
    }
  }
  if (diagnostics.empty())
    if (auto configured = std::getenv("SIMPLENOTE_DIAGNOSTICS_DIR")) diagnostics = configured;
  if (!diagnostics.empty()) {
    if (!fs::is_directory(diagnostics))
      throw std::runtime_error("Diagnostics export directory is unavailable");
    state_->diagnostics = fs::canonical(diagnostics);
  }
  for (auto const& replica : replicas) state_->replicas.push_back(configure(replica));
  std::ifstream input{bootstrap};
  std::string password;
  std::getline(input, state_->bootstrap_user);
  std::getline(input, password);
  if (!Email(state_->bootstrap_user)) throw std::runtime_error("Bootstrap email missing");
  auto path = state_->User(state_->bootstrap_user);
  if (!fs::exists(state_->root / path)) {
    if (password.size() < 10) throw std::runtime_error("Bootstrap password missing");
    state_->Save(path, state_->Account(password));
  }
  if (auto configured = std::getenv("SIMPLENOTE_BOOTSTRAP_APP")) {
    std::string app{configured};
    if (!Identifier(app) || app == "console") { state_->startup_error = "Invalid bootstrap application ID"; return; }
    std::error_code error;
    bool enabled = fs::exists(state_->root / state_->App(app) / "enabled", error);
    if (error || (!enabled && !state_->CreateWorkspace(app, state_->bootstrap_user))) {
      state_->startup_error = "Could not provision bootstrap application workspace"; return;
    }
    // Existing workspaces retain every owner/role. Export is separately gated
    // by the normal bootstrap account actually owning this exact workspace.
    if (auto output = std::getenv("SIMPLENOTE_BOOTSTRAP_PUSH_PUBLIC_FILE")) {
      fs::path path{output};
      if (!path.is_absolute() || state_->Role(app, state_->bootstrap_user) != "owner") {
        state_->startup_error = "Bootstrap public trust anchor requires the application owner and an absolute output path"; return;
      }
      auto result = ReadOrCreateProviderPublicKey(state_->root, app,
          [this](auto const& path, auto const& bytes) { return state_->SaveAccount(path, bytes); });
      if (!result.ok) { state_->startup_error = result.error; return; }
      Reader public_key{result.payload.bytes}; auto key = public_key.Text(4096);
      std::string properties = app + "=" + key + "\n";
      if (!public_key.Done() || !update_lab::AtomicWrite(path, Bytes(properties.begin(), properties.end()))) {
        state_->startup_error = "Could not export public PUSH trust anchor"; return;
      }
    }
  } else if (std::getenv("SIMPLENOTE_BOOTSTRAP_PUSH_PUBLIC_FILE")) {
    state_->startup_error = "Bootstrap trust anchor export requires an explicit bootstrap application";
  }
}
bool Service::StartupReady() const { return state_->startup_error.empty(); }
std::string Service::StartupError() const { return state_->startup_error; }
Service::~Service() = default;
Frame Service::Handle(std::string const& uid, Frame request) {
  Frame reply{protocol, Reply, "", 0, {}, request.request};
  if (request.protocol != protocol) return {protocol, Error, "", 0, {}, request.request};
  Writer output;
  if (!StartupReady()) { output.Text(StartupError()); reply.kind = Error; reply.payload = std::move(output.bytes); return reply; }
  try { output = state_->Run(uid, request); }
  catch (Failure const& error) { reply.kind = Error; output.Text(error.message); }
  catch (std::exception const&) { reply.kind = Error; output.Text("Storage unavailable"); }
  reply.payload = std::move(output.bytes);
  return reply;
}
bool Service::Backup(fs::path const& destination, std::size_t keep) {
  try {
    fs::create_directories(destination);
    auto parent = fs::canonical(destination);
    if (parent == state_->root || fs::relative(parent, state_->root).generic_string().find("..") != 0)
      return false;
    auto name = std::to_string(Now()) + "-" + Hex(Random(4));
    auto pending = parent / (name + ".pending");
    fs::copy(state_->root, pending, fs::copy_options::recursive);
    fs::rename(pending, parent / name);
    std::vector<fs::path> backups;
    for (auto const& entry : fs::directory_iterator(parent)) {
      if (!entry.is_directory() || entry.is_symlink()) continue;
      auto label = entry.path().filename().string();
      auto dash = label.find('-');
      if (dash == std::string::npos || dash == 0 || label.size() != dash + 9 ||
          label.substr(0, dash).find_first_not_of("0123456789") != std::string::npos ||
          label.substr(dash + 1).find_first_not_of("0123456789abcdef") != std::string::npos) continue;
      backups.push_back(entry.path());
    }
    std::sort(backups.begin(), backups.end());
    keep = std::max<std::size_t>(keep, 1);
    for (std::size_t n = 0; n + keep < backups.size(); ++n) fs::remove_all(backups[n]);
    return true;
  } catch (std::exception const&) { return false; }
}
}
