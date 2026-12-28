#include "client.h"
#ifdef NOTE_DISTRIBUTION_CLI
#include "distribution_cli.h"
#include "space_cli.h"
#endif
#include "editor_private_input.h"
#include <cstdlib>
#include <charconv>
#include <fstream>
#include <iostream>
#include <thread>

int main(int argc, char** argv) {
  using namespace note;
  using namespace apptraverse::example::shared_editor;
  std::string password_file, registration_parent;
  bool password_stdin = false, check_input = false;
  int first = 1;
  for (; first < argc; ++first) {
    std::string option{argv[first]};
    if (option == "--password-file" && first + 1 < argc && password_file.empty()) password_file = argv[++first];
    else if (option == "--registration-parent" && first + 1 < argc && registration_parent.empty()) registration_parent = argv[++first];
    else if (option == "--password-stdin" && !password_stdin) password_stdin = true;
    else if (option == "--check-private-input" && !check_input) check_input = true;
    else break;
  }
  if (!password_file.empty() && password_stdin) return 2;
  std::vector<char*> positional{argv[0]};
  positional.insert(positional.end(), argv + first, argv + argc);
  argc = static_cast<int>(positional.size()); argv = positional.data();
  if (check_input && argc != 1) return 2;
#ifdef NOTE_DISTRIBUTION_CLI
  if (argc > 1 && std::string_view{argv[1]} == "space") {
    if (argc < 5 || password_stdin || !password_file.empty()) return 2;
    return SpaceCli(argv[2], argv[3], {argv + 4, argv + argc}, std::move(registration_parent));
  }
  if (argc > 1 && std::string_view{argv[1]} == "distribution-discover") {
    if ((argc != 4 && argc != 5) || password_stdin || !password_file.empty()) return 2;
    return DiscoverDistributionServices(argv[2], argv[3], argc == 5 ? argv[4] : "", std::move(registration_parent));
  }
#endif
  bool const help = argc == 2 && std::string_view{argv[1]} == "--help";
  if ((argc < 6 && !check_input) || help) {
    auto& usage = help ? std::cout : std::cerr;
    usage << "Usage: " << std::filesystem::path{argv[0]}.filename().string() << " [--password-file PRIVATE_FILE | --password-stdin] [--registration-parent UID] UID PROFILE APP EMAIL command [arguments...]\n"
                 "Commands: create APP, grant EMAIL ROLE, dashboard, write TEXT, read,\n"
                 "publish PLATFORM VERSION FILE SHA256 CHANNEL, download PLATFORM CHANNEL OUTPUT,\n"
#ifdef NOTE_DISTRIBUTION_CLI
                 "Discovery: simplenote_cli [--registration-parent UID] distribution-discover DISCOVERY_UID PROFILE [SERVICE]\n"
                 "UID spaces: simplenote_cli [--registration-parent UID] space AUTHORITY_UID PROFILE OPERATION [arguments...]\n"
                 "Operations: create, list, grant, revoke, grants, publish, releases, manifest, stats, download, link, unlink, public\n"
                 "distribution-publish-managed RELEASE SHA256 ENVELOPE [BETA_CHECK],\n"
                 "distribution-beta balance|issue|inspect|redeem-change|dispute|cancel|fund-hosting [arguments...],\n"
                 "distribution-stats [INSTANCE_UID],\n"
                 "hosting-deploy DEPLOYMENT_ID RELEASE REPLICAS SPREAD [PEER_UID...], hosting-status DEPLOYMENT_ID,\n"
                 "distribution-publish PUBLICATION APP_STORE_DIR, distribution-manifest stable|beta [OUTPUT_CATALOG],\n"
                 "distribution-select stable|beta EXPECTED_OR_none PUBLICATION, distribution-rollback CHANNEL EXPECTED PUBLICATION,\n"
#endif
                 "diagnostics PLATFORM VERSION, logs PLATFORM VERSION [OUTPUT_JSON].\n"
                 "declare-telemetry-build PLATFORM VERSION PRODUCT COMMIT [BUILD_ID],\n"
                 "enroll-telemetry PLATFORM VERSION PRODUCT COMMIT [BUILD_ID].\n"
                 "google-set desktop|web|ios CLIENT_ID, google-status desktop|web|ios, google-remove desktop|web|ios,\n"
                 "registration-set PARENT_UID, registration-status, registration-reset, registration-export OUTPUT_JSON.\n"
                 "Password: private file/stdin, SIMPLENOTE_PASSWORD compatibility, otherwise hidden terminal prompt.\n"
                 "--check-private-input validates input locally without creating a network context.\n";
    return help ? 0 : 2;
  }
  if (!registration_parent.empty()) {
    if (registration_parent.size() != 36 || registration_parent == "00000000-0000-0000-0000-000000000000") return 2;
    for (std::size_t i = 0; i < registration_parent.size(); ++i) {
      auto c = registration_parent[i]; bool dash = i == 8 || i == 13 || i == 18 || i == 23;
      if (dash ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return 2;
    }
  }
  std::string password;
  bool input_ok = false;
  if (!password_file.empty()) input_ok = ReadPrivateFile(std::filesystem::path{password_file}, 256, password);
  else if (password_stdin) input_ok = ReadPrivateStdin(256, password, true);
  else if (auto compatibility = std::getenv("SIMPLENOTE_PASSWORD")) { password = compatibility; input_ok = !password.empty() && password.size() <= 256; }
  else input_ok = ReadPrivateStdin(256, password, true);
  while (!password.empty() && (password.back() == '\n' || password.back() == '\r')) password.pop_back();
  if (!input_ok || password.empty()) { WipePrivate(password); std::cerr << "Private password input unavailable or invalid\n"; return 3; }
  if (check_input) { WipePrivate(password); std::cout << "PRIVATE_INPUT_PASS\n"; return 0; }
  std::string endpoint = argv[1], app = argv[3], email = argv[4], command = argv[5];
  if (endpoint.size() != 36 || !Identifier(app)) return 2;
  Connection client{argv[2], endpoint, std::move(registration_parent)};
  Bytes response;
  bool ok{};
  auto call = [&](unsigned signal, Writer request) {
    client.Call(signal, std::move(request.bytes), [&](bool success, Bytes bytes) {
      ok = success; response = std::move(bytes);
    });
    while (client.Busy()) {
      client.Tick();
      std::this_thread::sleep_for(std::chrono::milliseconds{8});
    }
    if (!ok) {
      Reader error{response};
      std::cerr << error.Text(512) << '\n' << client.Diagnostics() << '\n';
    }
    return ok;
  };
  Writer auth;
  auth.Text(app); auth.Text(email); auth.Text(password);
  WipePrivate(password);
  if (!call(command == "register" ? Register : Login, std::move(auth))) return 1;
  Reader session{response};
  auto token = session.Text(64);
  auto request = [&] {
    Writer result;
    result.Text(app); result.Text(token);
    return result;
  };
  if (command == "register") return 0;
#ifdef NOTE_DISTRIBUTION_CLI
  if (command.starts_with("distribution-") || command.starts_with("hosting-")) {
    std::vector<std::string> arguments(argv + 6, argv + argc);
    return DistributionCli(command, arguments, request, call, response);
  }
#endif
  bool const google = command == "google-set" || command == "google-status" || command == "google-remove";
  bool const registration = command == "registration-set" || command == "registration-status" || command == "registration-reset" || command == "registration-export";
  if (google || registration) {
    bool const status = command == "google-status" || command == "registration-status";
    bool const set = command == "google-set" || command == "registration-set";
    if (argc != (google ? (set ? 8 : 7) : (set || command == "registration-export" ? 7 : 6))) return 2;
    std::string type = google ? argv[6] : "";
    if (google && type != "desktop" && type != "web" && type != "ios") return 2;
    auto query = request(); if (google) query.Text(type);
    if (!call(google ? GoogleStatus : RegistrationStatus, std::move(query))) return 1;
    Reader state{response}; auto json = state.Text(4096);
    if (!state.Done()) return 1;
    if (command == "registration-export") return !update_lab::AtomicWrite(argv[6], Bytes(json.begin(), json.end()));
    if (status) { std::cout << json << '\n'; return 0; }
    constexpr std::string_view field = "\"generation\":";
    auto at = json.find(field); if (at == json.npos) return 1;
    at += field.size(); std::uint64_t generation{};
    auto parsed = std::from_chars(json.data() + at, json.data() + json.size(), generation);
    if (parsed.ec != std::errc{} || parsed.ptr == json.data() + at) return 1;
    auto change = request(); change.Number(generation); if (google) change.Text(type);
    if (set) change.Text(argv[google ? 7 : 6]);
    unsigned operation = google ? (set ? GoogleConfigure : GoogleDisable) : (set ? RegistrationConfigure : RegistrationReset);
    if (!call(operation, std::move(change))) return 1;
    Reader result{response}; json = result.Text(4096);
    if (!result.Done()) return 1;
    std::cout << json << '\n'; return 0;
  }

  if ((command == "declare-telemetry-build" || command == "enroll-telemetry") && (argc == 10 || argc == 11)) {
    auto data = request();
    data.Text(argv[6]); data.Text(argv[7]); data.Text(argv[8]); data.Text(argv[9]);
    if (argc == 11) data.Text(argv[10]);
    return !call(command == "declare-telemetry-build" ? DeclareTelemetryBuild : RecordInstall,
                 std::move(data));
  }
  if (command == "create" && argc == 7) {
    auto data = request(); data.Text(argv[6]);
    return !call(CreateApp, std::move(data));
  }
  if (command == "grant" && argc == 8) {
    auto data = request(); data.Text(argv[6]); data.Text(argv[7]);
    return !call(Grant, std::move(data));
  }
  if (command == "dashboard") {
    if (!call(Dashboard, request())) return 1;
    Reader info{response};
    std::cout << "Role: " << info.Text(16) << '\n';
    auto count = info.Number();
    for (std::uint64_t i = 0; i < count; ++i) {
      auto platform = info.Text(16), version = info.Text(64);
      auto total = info.Number(), active = info.Number();
      std::cout << platform << '\t' << version << '\t' << total << '\t' << active << '\n';
    }
    return 0;
  }
  if ((command == "diagnostics" && argc == 8) ||
      (command == "logs" && (argc == 8 || argc == 9))) {
    auto scoped = [&] {
      auto data = request();
      data.Text(argv[6]); data.Text(argv[7]);
      return data;
    };
    if (command == "diagnostics") {
      if (!call(DiagnosticsSummary, scoped())) return 1;
      Reader result{response};
      auto json = result.Text(48 * 1024);
      if (!result.Done()) return 1;
      std::cout << json << '\n';
      return 0;
    }
    Bytes details;
    std::uint64_t total = 0;
    std::string generation;
    do {
      auto data = scoped();
      data.Number(details.size());
      data.Text(generation);
      if (!call(DiagnosticsDetails, std::move(data))) return 1;
      Reader result{response};
      auto received_generation = result.Text(36);
      auto size = result.Number();
      auto chunk = result.Blob(artifact_chunk);
      if (!result.Done() || received_generation.size() != 36 ||
          (!generation.empty() && generation != received_generation) ||
          size > 2 * 1024 * 1024 || size < details.size() ||
          chunk.size() > size - details.size() ||
          (total && size != total) || (chunk.empty() && details.size() < size)) return 1;
      total = size;
      generation = std::move(received_generation);
      details.insert(details.end(), chunk.begin(), chunk.end());
    } while (details.size() < total);
    if (argc == 9) return !update_lab::AtomicWrite(argv[8], details);
    std::cout.write(reinterpret_cast<char const*>(details.data()), details.size());
    std::cout << '\n';
    return !std::cout;
  }
  if (command == "publish" && argc == 11) {
    Bytes artifact;
    if (!update_lab::ReadFile(argv[8], artifact, 128UL * 1024 * 1024) || artifact.empty()) return 2;
    auto release = [&] {
      auto data = request();
      data.Text(argv[6]); data.Text(argv[7]);
      return data;
    };
    auto begin = release();
    begin.Number(artifact.size()); begin.Text(argv[9]); begin.Number(1);
    if (!call(PublishBegin, std::move(begin))) return 1;
    Reader started{response};
    auto offset = started.Number();
    if (!started.Done() || offset > artifact.size()) return 1;
    std::cout << "Uploading from byte " << offset << " of " << artifact.size() << std::endl;
    while (offset < artifact.size()) {
      auto block = std::span{artifact}.subspan(offset);
      block = block.first(std::min<std::size_t>(block.size(), artifact_chunk));
      auto chunk = release();
      chunk.Number(offset); chunk.Blob(block);
      if (!call(PublishChunk, std::move(chunk))) return 1;
      Reader written{response};
      offset += block.size();
      if (written.Number() != offset || !written.Done()) return 1;
      if (offset == artifact.size() || offset % (artifact_chunk * 8) == 0)
        std::cout << "Uploaded " << offset << " of " << artifact.size() << " bytes" << std::endl;
    }
    if (!call(PublishFinish, release())) return 1;
    auto deploy = release();
    deploy.Text(argv[10]);
    return !call(Promote, std::move(deploy));
  }
  if (command == "download" && argc == 9) {
    auto channel = [&] {
      auto data = request();
      data.Text(argv[6]); data.Text(argv[7]);
      return data;
    };
    if (!call(Latest, channel())) return 1;
    Reader latest{response};
    auto version = latest.Text(64);
    auto manifest_bytes = latest.Blob(1024);
    Reader manifest{manifest_bytes};
    auto size = manifest.Number();
    auto hash = manifest.Text(64);
    auto schema = manifest.Number();
    if (!latest.Done() || !manifest.Done() || !Identifier(version) ||
        !size || size > 128UL * 1024 * 1024) return 1;
    Bytes artifact;
    artifact.reserve(size);
    while (artifact.size() < size) {
      auto chunk = channel();
      chunk.Text(version); chunk.Number(artifact.size());
      if (!call(Download, std::move(chunk))) return 1;
      Reader data{response};
      auto bytes = data.Blob(artifact_chunk);
      if (!data.Done() || bytes.empty() || bytes.size() > size - artifact.size()) return 1;
      artifact.insert(artifact.end(), bytes.begin(), bytes.end());
    }
    if (!update_lab::AtomicWrite(argv[8], artifact)) return 1;
    std::cout << version << " schema=" << schema << " SHA256 " << hash << '\n';
    return 0;
  }
  if (command == "read" || (command == "write" && argc == 7)) {
    auto data = request();
    data.Number(0); data.Number(0); data.Text(""); data.Text("");
    if (!call(Sync, std::move(data))) return 1;
    DocumentValue doc;
    Reader snapshot{response};
    if (!DecodeDocument(snapshot.Blob(96 * 1024), doc) || !snapshot.Done()) return 1;
    if (command == "write") {
      auto update = request();
      update.Number(doc.revision);
      update.Number(std::chrono::system_clock::now().time_since_epoch().count());
      update.Text(doc.text); update.Text(argv[6]);
      if (!call(Sync, std::move(update))) return 1;
      Reader result{response};
      if (!DecodeDocument(result.Blob(96 * 1024), doc) || !result.Done()) return 1;
    }
    std::cout << doc.text << '\n';
    return 0;
  }
  return 2;
}
