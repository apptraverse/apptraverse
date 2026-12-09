#include "editor_google.h"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

namespace note {
namespace {
std::uint64_t Now() {
  return std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
}
std::string Hex(std::span<unsigned char const> bytes) {
  constexpr char digits[] = "0123456789abcdef";
  std::string result;
  for (auto byte : bytes) { result += digits[byte >> 4]; result += digits[byte & 15]; }
  return result;
}
std::string Digest(std::string const& value) {
  unsigned char bytes[32];
  if (!EVP_Digest(value.data(), value.size(), bytes, nullptr, EVP_sha256(), nullptr)) return {};
  return Hex(bytes);
}
bool Nonce(std::string const& value) {
  return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == value.npos;
}
std::optional<Bytes> Load(fs::path const& path) {
  if (!fs::exists(path)) return {};
  Bytes value;
  if (!update_lab::ReadFile(path, value, 8192)) return {};
  return value;
}
EditorAccountResult Reject(char const* message) { return {false, {}, message}; }
EditorAccountResult Text(std::string const& value) {
  EditorAccountResult result{true, {}, {}}; result.payload.Text(value); return result;
}
std::optional<GoogleSubject> VerifyPython(std::string const& python,
    std::string const& helper, std::string const& client, std::string const& token,
    std::string const& nonce) {
  int input[2], output[2];
  if (socketpair(AF_UNIX, SOCK_STREAM, 0, input) != 0) return {};
  if (pipe(output) != 0) { close(input[0]); close(input[1]); return {}; }
  auto const child = fork();
  if (child < 0) { for (auto fd : {input[0], input[1], output[0], output[1]}) close(fd); return {}; }
  if (child == 0) {
    dup2(input[1], STDIN_FILENO); dup2(output[1], STDOUT_FILENO);
    int quiet = open("/dev/null", O_WRONLY); if (quiet >= 0) dup2(quiet, STDERR_FILENO);
    for (auto fd : {input[0], input[1], output[0], output[1]}) if (fd > 2) close(fd);
    execl(python.c_str(), python.c_str(), "-I", helper.c_str(), "--client-id", client.c_str(),
          "--nonce", nonce.c_str(), "--claims-lines", static_cast<char*>(nullptr));
    _exit(127);
  }
  close(input[1]); close(output[1]);
  std::size_t offset = 0;
  while (offset < token.size()) {
    auto sent = send(input[0], token.data() + offset, token.size() - offset, MSG_NOSIGNAL);
    if (sent <= 0) break;
    offset += static_cast<std::size_t>(sent);
  }
  shutdown(input[0], SHUT_WR); close(input[0]);
  fcntl(output[0], F_SETFL, fcntl(output[0], F_GETFL) | O_NONBLOCK);
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds{40};
  std::string result;
  int status{};
  bool finished = false;
  while (std::chrono::steady_clock::now() < deadline) {
    char buffer[512]; auto count = read(output[0], buffer, sizeof buffer);
    if (count > 0) result.append(buffer, static_cast<std::size_t>(count));
    if (result.size() > 1024) break;
    auto ended = waitpid(child, &status, WNOHANG);
    if (ended == child) {
      while ((count = read(output[0], buffer, sizeof buffer)) > 0)
        result.append(buffer, static_cast<std::size_t>(count));
      finished = true; break;
    }
    pollfd ready{output[0], POLLIN, 0}; (void)poll(&ready, 1, 20);
  }
  close(output[0]);
  if (!finished) { kill(child, SIGKILL); waitpid(child, &status, 0); return {}; }
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0 || offset != token.size()) return {};
  constexpr char issuer[] = "https://accounts.google.com\n";
  if (!result.starts_with(issuer)) return {};
  auto subject = result.substr(sizeof(issuer) - 1);
  if (subject.empty() || subject.back() != '\n') return {};
  subject.pop_back();
  if (subject.empty() || subject.size() > 255 || std::any_of(subject.begin(), subject.end(),
      [](unsigned char c) { return c < 33 || c > 126; })) return {};
  return GoogleSubject{"https://accounts.google.com", std::move(subject)};
}
}

GoogleAccountConfig ProductionGoogleAccountConfig() {
  auto client = std::getenv("APPTRAVERSE_EDITOR_GOOGLE_CLIENT_ID");
  auto helper = std::getenv("APPTRAVERSE_EDITOR_GOOGLE_VERIFIER");
  auto executable = std::getenv("APPTRAVERSE_EDITOR_GOOGLE_PYTHON");
  if (!client || !helper || !fs::path{helper}.is_absolute() || !fs::is_regular_file(helper)) return {};
  std::string id{client}, python = executable ? executable : "/usr/bin/python3";
  if (id.size() > 256 || !id.ends_with(".apps.googleusercontent.com") || !fs::path{python}.is_absolute()) return {};
  std::string script{helper};
  return {id, [python, script, id](auto const& token, auto const& nonce) {
    return VerifyPython(python, script, id, token, nonce);
  }};
}

EditorAccountResult HandleGoogleAccountCommand(unsigned command, unsigned mode,
    std::string const& app, std::string const& linked_email, std::string const& source,
    std::uint64_t request_id, Reader& request, fs::path const& root,
    AccountSave const& save, GoogleSession const& session, GoogleAccountConfig const& config) {
  if (app != "shared-editor" || mode > 1 || (mode == 1 && linked_email.empty()) ||
      config.client_id.empty() || !config.verify) return Reject("Google sign-in is not configured");
  auto base = fs::path{"apps"} / app;
  if (command == GoogleChallenge) {
    if (!request.Done()) return Reject("Invalid Google challenge request");
    unsigned char random[32]; if (RAND_bytes(random, sizeof random) != 1) return Reject("Challenge unavailable");
    auto nonce = Hex(random);
    Writer record; record.Number(1); record.Number(Now() + 600); record.Text(source);
    record.Number(mode); record.Text(linked_email); record.Number(0);
    record.Text(""); record.Text("");
    save(base / "google-challenges" / nonce, record.bytes);
    return Text(nonce);
  }
  if (command != GoogleFinish) return Reject("Invalid Google operation");
  auto nonce = request.Text(64), token = request.Text(32768);
  if (!request.Done() || !Nonce(nonce) || token.empty()) return Reject("Invalid Google proof");
  auto data = Load(root / base / "google-challenges" / nonce);
  if (!data) return Reject("Google challenge unavailable");
  Reader challenge{*data};
  auto schema = challenge.Number(), expiry = challenge.Number(); auto endpoint = challenge.Text(36);
  auto intended_mode = challenge.Number(); auto intended_account = challenge.Text(254);
  auto completed_request = challenge.Number(); auto digest = challenge.Text(64), result = challenge.Text(64);
  if (!challenge.Done() || schema != 1 || expiry < Now() || endpoint != source ||
      intended_mode != mode || intended_account != linked_email) return Reject("Google challenge does not match this endpoint");
  auto fingerprint = Digest(token);
  if (completed_request) {
    if (completed_request == request_id && digest == fingerprint && !result.empty()) return Text(result);
    return Reject("Google challenge was already used");
  }
  auto verified = config.verify(token, nonce);
  std::fill(token.begin(), token.end(), '\0');
  if (!verified || verified->issuer != "https://accounts.google.com" || verified->subject.empty())
    return Reject("Google identity verification failed");
  auto binding_path = base / "google-subjects" / Digest(verified->issuer + "\n" + verified->subject);
  auto bound = Load(root / binding_path);
  std::string email;
  if (bound) {
    Reader binding{*bound}; auto version = binding.Number();
    auto issuer = binding.Text(128), subject = binding.Text(255); email = binding.Text(254);
    if (!binding.Done() || version != 1 || issuer != verified->issuer || subject != verified->subject)
      return Reject("Invalid stored Google account binding");
  }
  if (mode == 1) {
    if (!email.empty() && email != linked_email) return Reject("Google identity is linked to another account");
    email = linked_email;
    if (!bound) {
      Writer binding; binding.Number(1); binding.Text(verified->issuer);
      binding.Text(verified->subject); binding.Text(email); save(binding_path, binding.bytes);
    }
  } else if (email.empty()) return Reject("Link Google from a signed-in account first");
  result = session(email);
  Writer finished; finished.Number(1); finished.Number(expiry); finished.Text(source);
  finished.Number(mode); finished.Text(linked_email); finished.Number(request_id);
  finished.Text(fingerprint); finished.Text(result);
  save(base / "google-challenges" / nonce, finished.bytes);
  return Text(result);
}
}
