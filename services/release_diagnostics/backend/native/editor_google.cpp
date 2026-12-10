#include "editor_google.h"
#include "google_provision.h"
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
  int send_flags = 0;
#ifdef MSG_NOSIGNAL
  send_flags = MSG_NOSIGNAL;
#elif defined(SO_NOSIGPIPE)
  int no_sigpipe = 1;
  (void)setsockopt(input[0], SOL_SOCKET, SO_NOSIGPIPE, &no_sigpipe, sizeof no_sigpipe);
#endif
  std::size_t offset = 0;
  while (offset < token.size()) {
    auto sent = send(input[0], token.data() + offset, token.size() - offset, send_flags);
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

GoogleAccountConfig ProductionGoogleAccountConfig(fs::path const& root,
    std::string const& app, AccountSave const& save, std::string const& type) {
  GoogleProviderSettings settings; bool exists{};
  if (!ReadGoogleProvider(root, app, type, settings, exists) || !exists || !settings.enabled) return {};
  auto helper = std::getenv("APPTRAVERSE_EDITOR_GOOGLE_VERIFIER");
  auto executable = std::getenv("APPTRAVERSE_EDITOR_GOOGLE_PYTHON");
  std::error_code helper_error;
  if (!helper || !fs::path{helper}.is_absolute() || !fs::is_regular_file(helper, helper_error) || helper_error) return {};
  std::string id{settings.client_id}, python = executable ? executable : "/usr/bin/python3";
  if (id.size() > 256 || !id.ends_with(".apps.googleusercontent.com") || !fs::path{python}.is_absolute()) return {};
  std::string script{helper};
  return {id, [python, script, id, root, app, settings, save](auto const& token, auto const& nonce) -> std::optional<GoogleSubject> {
    auto verified = VerifyPython(python, script, id, token, nonce);
    if (!verified || !MarkGoogleProviderVerified(root, app, settings, save)) return {};
    return verified;
  }, settings.client_type, settings.generation};
}

std::string GoogleProofClientType(fs::path const& root, std::string const& app, Reader request) {
  auto nonce = request.Text(64);
  if (!Nonce(nonce)) return {};
  std::optional<Bytes> bytes;
  if (!ReadAccountRecord(root / "apps" / app / "google-challenges" / nonce, bytes) || !bytes) return {};
  Reader in{*bytes};
  if (in.Number() != 2) return {};
  (void)in.Number(); (void)in.Text(36); (void)in.Number(); (void)in.Text(254);
  (void)in.Number(); (void)in.Text(64); (void)in.Text(64);
  auto type = in.Text(16);
  return type == "desktop" || type == "web" || type == "ios" ? type : std::string{};
}

EditorAccountResult HandleGoogleAccountCommand(unsigned command, unsigned mode,
    std::string const& app, std::string const& linked_email, std::string const& source,
    std::uint64_t request_id, Reader& request, fs::path const& root,
    AccountSave const& save, GoogleSession const& session, GoogleAccountConfig const& config) {
  if (!Identifier(app) || app == "console" || mode > 1 || (mode == 1 && (linked_email.empty() || linked_email == "test")) ||
      config.client_id.empty() || !config.verify) return Reject("Google sign-in is not configured");
  auto base = fs::path{"apps"} / app;
  if (command == GoogleChallenge) {
    if (!request.Done()) return Reject("Invalid Google challenge request");
    unsigned char random[32]; if (RAND_bytes(random, sizeof random) != 1) return Reject("Challenge unavailable");
    auto nonce = Hex(random);
    Writer record; record.Number(2); record.Number(Now() + 600); record.Text(source);
    record.Number(mode); record.Text(linked_email); record.Number(0);
    record.Text(""); record.Text("");
    record.Text(config.client_type); record.Text(config.client_id); record.Number(config.generation);
    if (!save(base / "google-challenges" / nonce, record.bytes)) return Reject("Could not save Google challenge");
    return Text(nonce);
  }
  if (command != GoogleFinish) return Reject("Invalid Google operation");
  auto nonce = request.Text(64), token = request.Text(32768);
  if (!request.Done() || !Nonce(nonce) || token.empty()) return Reject("Invalid Google proof");
  std::optional<Bytes> data;
  if (!ReadAccountRecord(root / base / "google-challenges" / nonce, data)) return Reject("Google challenge storage unavailable");
  if (!data) return Reject("Google challenge unavailable");
  Reader challenge{*data};
  auto schema = challenge.Number(), expiry = challenge.Number(); auto endpoint = challenge.Text(36);
  auto intended_mode = challenge.Number(); auto intended_account = challenge.Text(254);
  auto completed_request = challenge.Number(); auto digest = challenge.Text(64), result = challenge.Text(64);
  auto intended_type = challenge.Text(16), intended_id = challenge.Text(256);
  auto intended_generation = challenge.Number();
  if (!challenge.Done() || schema != 2 || intended_type != config.client_type ||
      intended_id != config.client_id || intended_generation != config.generation || expiry < Now() || endpoint != source ||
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
  std::optional<Bytes> bound;
  if (!ReadAccountRecord(root / binding_path, bound)) return Reject("Google account binding storage unavailable");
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
      binding.Text(verified->subject); binding.Text(email);
      if (!save(binding_path, binding.bytes)) return Reject("Could not save Google account binding");
    }
  } else if (email.empty()) return Reject("Link Google from a signed-in account first");
  auto issued = session(email);
  if (!issued || issued->empty()) return Reject("Could not save the account session");
  result = *issued;
  Writer finished; finished.Number(2); finished.Number(expiry); finished.Text(source);
  finished.Number(mode); finished.Text(linked_email); finished.Number(request_id);
  finished.Text(fingerprint); finished.Text(result);
  finished.Text(config.client_type); finished.Text(config.client_id); finished.Number(config.generation);
  if (!save(base / "google-challenges" / nonce, finished.bytes)) return Reject("Could not finish Google challenge");
  return Text(result);
}
}
