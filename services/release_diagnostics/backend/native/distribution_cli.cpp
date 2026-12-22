#include "distribution_cli.h"
#include "distribution.h"
#include "client.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <thread>

namespace note {
namespace {
int PublishManaged(std::vector<std::string> const& arguments, std::function<Writer()> const& authenticated,
                   DistributionCall const& call, Bytes const& response) {
  if ((arguments.size() != 3 && arguments.size() != 4) || !ManagedReleaseId(arguments[0])) return 2;
  auto const& release = arguments[0];
  fs::path const envelope{arguments[2]};
  std::error_code error;
  if (!fs::is_regular_file(envelope, error) || error) return 2;
  auto const size = fs::file_size(envelope, error);
  if (error) return 2;
  auto descriptor = EncodeManagedUpload({size, arguments[1], arguments.size() == 4 ? arguments[3] : ""});
  ManagedUpload upload;
  if (!DecodeManagedUpload(descriptor, upload)) return 2;
  auto request = [&] {
    auto payload = authenticated();
    payload.Text(release);
    return payload;
  };
  auto begin = request();
  begin.Blob(descriptor);
  if (!call(ManagedDistributionBegin, std::move(begin))) return 1;
  Reader begun{response};
  auto const count = begun.Number();
  auto offset = begun.Number();
  if (!begun.Done() || count != 1 || offset > size) return 1;
  std::ifstream input{envelope, std::ios::binary};
  input.seekg(static_cast<std::streamoff>(offset));
  while (offset < size) {
    Bytes bytes(static_cast<std::size_t>(std::min<std::uint64_t>(artifact_chunk, size - offset)));
    input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!input) return 2;
    auto payload = request();
    payload.Text("publication.atp");
    payload.Number(offset);
    payload.Blob(bytes);
    if (!call(ManagedDistributionChunk, std::move(payload))) return 1;
    Reader accepted{response};
    offset += bytes.size();
    if (accepted.Number() != offset || !accepted.Done()) return 1;
  }
  if (!call(ManagedDistributionCommit, request())) return 1;
  Reader receipt{response};
  auto const app = receipt.Text(48), published = receipt.Text(64);
  if (!receipt.Done() || !Identifier(app) || published != release) return 1;
  std::cout << "{\"application\":\"" << app << "\",\"release\":\"" << published << "\"}\n";
  return 0;
}
}

int DiscoverDistributionServices(std::string const& uid, fs::path const& profile, std::string const& kind,
                                 std::string registration_parent) {
  if (!DistributionUid(uid) || (!kind.empty() && !Identifier(kind))) return 2;
  Connection client{profile, uid, std::move(registration_parent)};
  Writer request;
  request.Text(kind);
  bool success = false;
  std::vector<DistributionService> services;
  client.Call(DistributionDiscover, std::move(request.bytes), [&](bool ok, Bytes reply) {
    success = ok && DecodeDistributionServices(reply, services);
    if (!ok) std::cerr << Reader{reply}.Text(512) << '\n';
  });
  while (client.Busy()) {
    client.Tick();
    std::this_thread::sleep_for(std::chrono::milliseconds{8});
  }
  if (!success || (!kind.empty() && std::any_of(services.begin(), services.end(), [&](auto const& service) {
        return service.kind != kind;
      }))) return 1;
  std::cout << '[';
  for (std::size_t index = 0; index < services.size(); ++index) {
    auto const& service = services[index];
    if (index) std::cout << ',';
    std::cout << "{\"service\":\"" << service.kind << "\",\"uid\":\"" << service.uid << "\"}";
  }
  std::cout << "]\n";
  return 0;
}

int DistributionCli(std::string const& command, std::vector<std::string> const& arguments,
    std::function<Writer()> const& authenticated, DistributionCall const& call, Bytes const& response) {
  if (command == "hosting-deploy" || command == "hosting-status") {
    bool const deploy = command == "hosting-deploy";
    if (deploy ? arguments.size() < 4 || arguments.size() > 20 : arguments.size() != 1) return 2;
    auto request = authenticated();
    if (deploy) request.Number(arguments.size());
    for (auto const& argument : arguments) request.Text(argument);
    if (!call(deploy ? HostingDeploy : HostingDeploymentStatus, std::move(request))) return 1;
    Reader reply{response};
    auto result = reply.Text(16 * 1024);
    if (result.empty() || !reply.Done()) return 1;
    std::cout << result << '\n';
    return 0;
  }
  if (command == "distribution-beta" || command == "distribution-stats") {
    bool const beta = command == "distribution-beta";
    if (beta ? arguments.empty() || arguments.size() > 4 : arguments.size() > 1) return 2;
    auto request = authenticated();
    if (beta) {
      for (auto const& argument : arguments) request.Text(argument);
    } else request.Text(arguments.empty() ? "" : arguments.front());
    if (!call(beta ? DistributionBetaCredits : DistributionHostingStats, std::move(request))) return 1;
    Reader reply{response};
    auto json = reply.Text(16 * 1024);
    if (json.empty() || !reply.Done()) return 1;
    std::cout << json << '\n';
    return 0;
  }
  if (command == "distribution-publish-managed") return PublishManaged(arguments, authenticated, call, response);
  if (command == "distribution-manifest" && (arguments.size() == 1 || arguments.size() == 2)) {
    auto request = authenticated(); request.Text(arguments[0]);
    if (!call(DistributionManifest, std::move(request))) return 1;
    Reader reply{response}; auto publication = reply.Text(64); auto bytes = reply.Blob(artifact_chunk);
    if (!reply.Done()) return 1;
    if (arguments.size() == 2 && !update_lab::AtomicWrite(arguments[1], bytes)) return 1;
    std::cout << "Publication: " << (publication.empty() ? "unmanaged-or-empty" : publication)
              << "; native catalog bytes: " << bytes.size() << '\n';
    return 0;
  }
  if ((command == "distribution-select" || command == "distribution-rollback") && arguments.size() == 3) {
    auto request = authenticated(); request.Text(arguments[0]);
    request.Text(arguments[1] == "none" ? "" : arguments[1]); request.Text(arguments[2]);
    if (!call(DistributionSelect, std::move(request))) return 1;
    Reader reply{response}; auto selected = reply.Text(64);
    if (!reply.Done() || selected != arguments[2]) return 1;
    std::cout << "Selected " << selected << " for " << arguments[0] << '\n'; return 0;
  }
  if (command != "distribution-publish" || arguments.size() != 2 || !Identifier(arguments[0]) || arguments[0] == "none") return 2;
  fs::path root{arguments[1]};
  std::error_code error;
  if (fs::is_symlink(root, error) || error || !fs::is_directory(root, error) || error) return 2;
  std::vector<DistributionFile> files;
  auto add = [&](fs::path const& relative) {
    auto path = root / relative;
    if (!DistributionPath(relative.generic_string()) || fs::is_symlink(path, error) || error ||
        !fs::is_regular_file(path, error) || error) return false;
    auto size = fs::file_size(path, error);
    if (error || !size || size > update_lab::kMaxBlobSize) return false;
    files.push_back({relative.generic_string(), size}); return true;
  };
  if (!add("catalog.bin")) return 2;
  for (auto name : {"images", "fixtures"}) {
    auto directory = root / name;
    auto exists = fs::exists(directory, error);
    if (error) return 2;
    if (!exists) continue;
    if (fs::is_symlink(directory, error) || error) return 2;
    fs::recursive_directory_iterator item{directory, error}, end;
    for (; !error && item != end; item.increment(error)) {
      auto status = item->symlink_status(error);
      if (error || fs::is_symlink(status)) return 2;
      if (fs::is_directory(status)) continue;
      if (!fs::is_regular_file(status) || !add(item->path().lexically_relative(root))) return 2;
    }
    if (error) return 2;
  }
  std::sort(files.begin(), files.end(), [](auto const& a, auto const& b) { return a.path < b.path; });
  auto metadata = EncodeDistributionFiles(files);
  std::vector<DistributionFile> validated;
  if (!DecodeDistributionFiles(metadata, validated)) return 2;
  auto request = authenticated(); request.Text(arguments[0]); request.Blob(metadata);
  if (!call(DistributionBegin, std::move(request))) return 1;
  Reader begun{response}; auto count = begun.Number();
  if (count != files.size()) return 1;
  std::vector<std::uint64_t> offsets;
  for (auto const& file : files) { auto offset = begun.Number(); if (offset > file.size) return 1; offsets.push_back(offset); }
  if (!begun.Done()) return 1;
  std::uint64_t total = 0, sent = 0;
  for (unsigned index = 0; index < files.size(); ++index) {
    auto const& file = files[index]; auto offset = offsets[index]; total += file.size; sent += offset;
    std::ifstream input{root / file.path, std::ios::binary};
    input.seekg(static_cast<std::streamoff>(offset));
    while (offset < file.size) {
      Bytes bytes(static_cast<std::size_t>(std::min<std::uint64_t>(artifact_chunk, file.size - offset)));
      input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
      if (!input) return 2;
      auto chunk = authenticated(); chunk.Text(arguments[0]); chunk.Text(file.path); chunk.Number(offset); chunk.Blob(bytes);
      if (!call(DistributionChunk, std::move(chunk))) return 1;
      Reader reply{response}; auto next = reply.Number();
      if (!reply.Done() || next != offset + bytes.size()) return 1;
      offset = next; sent += bytes.size();
    }
  }
  auto commit = authenticated(); commit.Text(arguments[0]);
  if (!call(DistributionCommit, std::move(commit))) return 1;
  Reader reply{response}; auto id = reply.Text(64);
  if (!reply.Done() || id != arguments[0]) return 1;
  std::cout << "Published " << id << ": " << files.size() << " files, " << sent << '/' << total
            << " bytes; channels unchanged\n";
  return 0;
}
}
