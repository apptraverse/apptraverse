#include "space_cli.h"
#if !defined(APPTRAVERSE_SERVICE_GATEWAY)
#include "client.h"
#endif
#include "distribution.h"
#include "editor_private_input.h"
#include <array>
#include <iostream>
#include <random>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include DISTRIBUTION_CNG_HEADER
#else
#include <fcntl.h>
#include <unistd.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

namespace note {
namespace {
std::string Hex(std::span<std::uint8_t const> data) {
  std::string hex;
  for (auto byte : data) {
    hex += "0123456789abcdef"[byte >> 4];
    hex += "0123456789abcdef"[byte & 15];
  }
  return hex;
}

std::string Hash(std::span<std::uint8_t const> data) {
  std::array<std::uint8_t, 32> digest{};
#ifdef _WIN32
  BCRYPT_ALG_HANDLE algorithm{};
  if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return {};
  // The CLI targets Windows 7. BCryptHash requires Windows 10.
  DWORD object_size{}, written{};
  bool ok = BCRYPT_SUCCESS(BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH,
      reinterpret_cast<PUCHAR>(&object_size), sizeof(object_size), &written, 0)) &&
      written == sizeof(object_size);
  Bytes object(ok ? object_size : 0);
  BCRYPT_HASH_HANDLE hash{};
  if (ok && BCRYPT_SUCCESS(BCryptCreateHash(algorithm, &hash, object.data(), object_size, nullptr, 0, 0))) {
    ok = BCRYPT_SUCCESS(BCryptHashData(hash, const_cast<PUCHAR>(data.data()),
                                      static_cast<ULONG>(data.size()), 0)) &&
         BCRYPT_SUCCESS(BCryptFinishHash(hash, digest.data(), static_cast<ULONG>(digest.size()), 0));
    BCryptDestroyHash(hash);
  } else {
    ok = false;
  }
  BCryptCloseAlgorithmProvider(algorithm, 0);
  if (!ok) return {};
#else
  if (EVP_Digest(data.data(), data.size(), digest.data(), nullptr, EVP_sha256(), nullptr) != 1) return {};
#endif
  return Hex(digest);
}

bool NewToken(fs::path const& file) {
  std::array<std::uint8_t, 32> random{};
#ifdef _WIN32
  if (BCryptGenRandom(nullptr, random.data(), random.size(), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
    return false;
  auto token = Hex(random);
  auto handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle == INVALID_HANDLE_VALUE) return false;
  DWORD written{};
  bool ok = WriteFile(handle, token.data(), token.size(), &written, nullptr) &&
            written == token.size() && FlushFileBuffers(handle);
  return CloseHandle(handle) && ok;
#else
  if (RAND_bytes(random.data(), random.size()) != 1) return false;
  auto token = Hex(random);
  int fd = open(file.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
  if (fd < 0) return false;
  bool ok = write(fd, token.data(), token.size()) == static_cast<ssize_t>(token.size()) && fsync(fd) == 0;
  return close(fd) == 0 && ok;
#endif
}

struct Requests {
  SpaceRequest request;
  Bytes reply;
  bool Call(unsigned command, Writer data) {
    reply.clear();
    bool ok = request(command, std::move(data.bytes), reply);
    if (!ok) {
      Reader error{reply};
      auto code = error.Text(64);
      if (error.Done() && (code == "SPACE_INVALID" || code == "SPACE_DENIED" ||
                           code == "SPACE_CONFLICT" || code == "SPACE_HASH_MISMATCH"))
        std::cerr << code << '\n';
      else
        std::cerr << "Space service unavailable\n";
    }
    return ok;
  }
};

Writer ReleaseRequest(std::string const& space, std::string const& version) {
  Writer request;
  request.Text(space);
  request.Text(version);
  return request;
}

int Publish(Requests& rpc, std::string const& space, std::string const& version, fs::path const& path) {
  Bytes artifact;
  if (!update_lab::ReadFile(path, artifact, space_artifact_limit) || artifact.empty()) return 2;
  auto digest = Hash(artifact);
  if (!SpaceDigest(digest)) return 1;
  auto begin = ReleaseRequest(space, version);
  begin.Number(artifact.size());
  begin.Text(digest);
  if (!rpc.Call(SpaceBegin, std::move(begin))) return 1;
  Reader started{rpc.reply};
  auto offset = started.Number();
  if (!started.Done() || offset > artifact.size()) return 1;
  while (offset < artifact.size()) {
    auto chunk = ReleaseRequest(space, version);
    auto data = std::span{artifact}.subspan(offset);
    data = data.first(std::min<std::size_t>(data.size(), artifact_chunk));
    chunk.Number(offset);
    chunk.Blob(data);
    if (!rpc.Call(SpaceChunk, std::move(chunk))) return 1;
    Reader response{rpc.reply};
    offset += data.size();
    if (response.Number() != offset || !response.Done()) return 1;
  }
  if (!rpc.Call(SpaceCommit, ReleaseRequest(space, version)) || !rpc.reply.empty()) return 1;
  std::cout << version << " " << artifact.size() << " " << digest << '\n';
  return 0;
}

int DownloadSpace(Requests& rpc, unsigned command, Writer prefix, fs::path const& file) {
  std::random_device random;
  auto ticket = (std::uint64_t{random()} << 32) | random();
  if (!ticket) return 1;
  Bytes artifact;
  std::string digest;
  std::uint64_t size{};
  do {
    auto request = prefix;
    request.Number(artifact.size());
    request.Number(ticket);
    if (!rpc.Call(command, std::move(request))) return 1;
    Reader response{rpc.reply};
    auto total = response.Number();
    auto hash = response.Text(64);
    auto chunk = response.Blob(artifact_chunk);
    if (!response.Done() || !total || total > space_artifact_limit || !SpaceDigest(hash) ||
        chunk.empty() || artifact.size() + chunk.size() > total) return 1;
    if (artifact.empty()) {
      size = total;
      digest = hash;
      artifact.reserve(size);
    } else if (total != size || hash != digest) return 1;
    artifact.insert(artifact.end(), chunk.begin(), chunk.end());
  } while (artifact.size() < size);
  if (Hash(artifact) != digest || !update_lab::AtomicWrite(file, artifact)) return 1;
  std::cout << size << " " << digest << '\n';
  return 0;
}

int Stats(Requests& rpc, std::string const& space, std::string const& version) {
  if (!rpc.Call(SpaceStats, ReleaseRequest(space, version))) return 1;
  Reader response{rpc.reply};
  std::string result = "{";
  for (auto name : {"uploads", "downloads"}) {
    auto count = response.Number();
    auto bytes = response.Number();
    auto ms = response.Number();
    auto measured = response.Number();
    if (measured > bytes || (measured && !ms)) return 1;
    if (result.size() > 1) result += ',';
    result += std::string{"\""} + name + "\":{\"count\":" + std::to_string(count) +
              ",\"bytes\":" + std::to_string(bytes) + ",\"milliseconds\":" + std::to_string(ms) +
              ",\"bytesPerSecond\":" + std::to_string(ms ? measured * 1000.0 / ms : 0.0) + "}";
  }
  if (!response.Done()) return 1;
  std::cout << result << "}\n";
  return 0;
}

int Grants(Requests& rpc, std::string const& space) {
  std::string after;
  std::uint64_t count{};
  do {
    if (!rpc.Call(SpaceGrants, ReleaseRequest(space, after))) return 1;
    Reader response{rpc.reply};
    count = response.Number();
    if (count > space_page_size) return 1;
    for (std::uint64_t i = 0; i < count; ++i) {
      auto subject = response.Text(36);
      auto action = response.Text(8);
      auto version = response.Text(64);
      auto enabled = response.Number();
      auto cursor = subject + "/" + action + "/" + version;
      if (!DistributionUid(subject) || (action != "publish" && action != "view" && action != "download") ||
          (!version.empty() && !Identifier(version)) || enabled > 1 || cursor <= after) return 1;
      after = cursor;
      std::cout << subject << ' ' << action << ' ' << (version.empty() ? "*" : version)
                << ' ' << enabled << '\n';
    }
    if (!response.Done()) return 1;
  } while (count == space_page_size);
  return 0;
}

int List(Requests& rpc, std::string const& space) {
  std::string after;
  std::uint64_t count;
  do {
    Writer request;
    if (!space.empty()) request.Text(space);
    request.Text(after);
    if (!rpc.Call(space.empty() ? SpaceList : SpaceReleases, std::move(request))) return 1;
    Reader response{rpc.reply};
    count = response.Number();
    if (count > space_page_size) return 1;
    for (std::uint64_t index = 0; index < count; ++index) {
      auto item = response.Text(101);
      if (item <= after || !(space.empty() ? SpaceId(item) : Identifier(item))) return 1;
      after = item;
      std::cout << item << '\n';
    }
    if (!response.Done()) return 1;
  } while (count == space_page_size);
  return 0;
}
}

#if !defined(APPTRAVERSE_SERVICE_GATEWAY)
int SpaceCli(std::string const& authority, fs::path const& profile,
             std::vector<std::string> const& args, std::string parent) {
  if (!DistributionUid(authority) || profile.empty() || args.empty() ||
      (!parent.empty() && !DistributionUid(parent))) return 2;
  Connection client{profile, authority, std::move(parent)};
  return RunSpaceCommands([&](unsigned command, Bytes data, Bytes& reply) {
    bool ok = false;
    client.Call(command, std::move(data), [&](bool success, Bytes payload) {
      ok = success;
      reply = std::move(payload);
    });
    while (client.Busy()) {
      client.Tick();
      std::this_thread::sleep_for(std::chrono::milliseconds{8});
    }
    return ok;
  }, args);
}
#endif

int RunSpaceCommands(SpaceRequest request, std::vector<std::string> const& args) {
  if (!request || args.empty()) return 2;
  auto const& op = args[0];
  Requests rpc{std::move(request), {}};
  if (op == "create" && args.size() == 2 && Identifier(args[1])) {
    Writer request;
    request.Text(args[1]);
    if (!rpc.Call(SpaceCreate, std::move(request))) return 1;
    Reader response{rpc.reply};
    auto space = response.Text(101);
    if (!response.Done() || !SpaceId(space) || space.substr(37) != args[1]) return 1;
    std::cout << space << '\n';
    return 0;
  }
  if (op == "list" && args.size() == 1) return List(rpc, {});
  if (op == "public" && args.size() == 3) {
    std::string token;
    if (!apptraverse::example::shared_editor::ReadPrivateFile(args[1], 64, token) || !SpaceDigest(token))
      return 2;
    Writer request;
    request.Text(token);
    return DownloadSpace(rpc, SpacePublic, std::move(request), args[2]);
  }
  if (args.size() < 2 || !SpaceId(args[1])) return 2;
  auto const& space = args[1];
  if (op == "releases" && args.size() == 2) return List(rpc, space);
  if (op == "grants" && args.size() == 2) return Grants(rpc, space);
  if (op == "stats" && (args.size() == 2 || (args.size() == 3 && Identifier(args[2]))))
    return Stats(rpc, space, args.size() == 2 ? "" : args[2]);
  if ((op == "grant" || op == "revoke") && args.size() == 5) {
    if (!DistributionUid(args[2]) || (args[3] != "publish" && args[3] != "view" && args[3] != "download") ||
        (args[4] != "*" && !Identifier(args[4]))) return 2;
    auto request = ReleaseRequest(space, args[4] == "*" ? "" : args[4]);
    request.Text(args[2]);
    request.Text(args[3]);
    request.Number(op == "grant");
    return rpc.Call(SpaceAccess, std::move(request)) && rpc.reply.empty() ? 0 : 1;
  }
  if (args.size() < 3 || !Identifier(args[2])) return 2;
  auto const& version = args[2];
  if (op == "publish" && args.size() == 4) return Publish(rpc, space, version, args[3]);
  auto request = ReleaseRequest(space, version);
  if (op == "manifest" && args.size() == 3) {
    if (!rpc.Call(SpaceManifest, std::move(request))) return 1;
    Reader response{rpc.reply};
    if (response.Text(101) != space || response.Text(64) != version) return 1;
    auto size = response.Number();
    auto hash = response.Text(64);
    if (!response.Done() || !size || size > space_artifact_limit || !SpaceDigest(hash)) return 1;
    std::cout << "{\"space\":\"" << space << "\",\"version\":\"" << version
              << "\",\"bytes\":" << size << ",\"sha256\":\"" << hash << "\"}\n";
    return 0;
  }
  if (op == "download" && args.size() == 4)
    return DownloadSpace(rpc, SpaceDownload, std::move(request), args[3]);
  if (op == "unlink" && args.size() == 3)
    return rpc.Call(SpaceUnlink, std::move(request)) && rpc.reply.empty() ? 0 : 1;
  if (op == "link" && args.size() == 4) {
    std::string token;
    auto const& path = args[3];
    if (!NewToken(path) || !apptraverse::example::shared_editor::ReadPrivateFile(path, 64, token) ||
        !SpaceDigest(token)) return 2;
    auto digest = Hash({reinterpret_cast<std::uint8_t const*>(token.data()), token.size()});
    if (!SpaceDigest(digest)) return 1;
    request.Text(digest);
    return rpc.Call(SpaceLink, std::move(request)) && rpc.reply.empty() ? 0 : 1;
  }
  return 2;
}
}
