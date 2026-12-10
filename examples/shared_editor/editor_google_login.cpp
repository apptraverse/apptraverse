#include "editor_google_login.h"
#include <algorithm>
#include <charconv>
#include <map>
#include <chrono>
#include <thread>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if defined(_WIN32)
#  include <windows.h>
#elif !defined(__ANDROID__) && !defined(__EMSCRIPTEN__) && !(defined(__APPLE__) && TARGET_OS_IPHONE)
#  include <fcntl.h>
#  include <poll.h>
#  include <signal.h>
#  include <sys/wait.h>
#  include <unistd.h>
#endif

namespace apptraverse::example::shared_editor {
std::string PublishedGoogleClient(std::string const& json,std::string const& type) {
  // Parse this versioned flat public metadata object completely. Prefixes,
  // duplicate fields, quoted booleans and trailing data are rejected.
  if (json.size() > 4096) return {};
  std::size_t at{};
  auto whitespace = [&] { while (at < json.size() && (json[at] == ' ' || json[at] == '\n' || json[at] == '\r' || json[at] == '\t')) ++at; };
  auto quoted = [&](std::string& out) {
    if (at == json.size() || json[at++] != '"') return false;
    auto begin = at;
    while (at < json.size() && json[at] != '"') {
      unsigned char c = json[at++]; if (c < 32 || c > 126 || c == '\\') return false;
    }
    if (at == json.size()) return false;
    out = json.substr(begin, at++ - begin); return true;
  };
  struct Value { char type; std::string text; };
  std::map<std::string, Value> values;
  whitespace(); if (at == json.size() || json[at++] != '{') return {};
  whitespace();
  if (at < json.size() && json[at] == '}') return {};
  for (;;) {
    std::string key; if (!quoted(key)) return {};
    whitespace(); if (at == json.size() || json[at++] != ':') return {};
    whitespace(); if (at == json.size()) return {};
    Value value{};
    if (json[at] == '"') { value.type = 's'; if (!quoted(value.text)) return {}; }
    else if (json.compare(at, 4, "true") == 0) { value.type = 'b'; value.text = "true"; at += 4; }
    else if (json.compare(at, 5, "false") == 0) { value.type = 'b'; value.text = "false"; at += 5; }
    else {
      value.type = 'n'; auto begin = at;
      while (at < json.size() && json[at] >= '0' && json[at] <= '9') ++at;
      if (at == begin || (at - begin > 1 && json[begin] == '0')) return {};
      std::uint64_t number{}; auto parsed = std::from_chars(json.data() + begin, json.data() + at, number);
      if (parsed.ec != std::errc{} || parsed.ptr != json.data() + at) return {};
      value.text = json.substr(begin, at - begin);
    }
    if (!values.emplace(std::move(key), std::move(value)).second) return {};
    whitespace(); if (at == json.size()) return {};
    auto next = json[at++]; if (next == '}') break;
    if (next != ',') return {};
    whitespace();
  }
  whitespace(); if (at != json.size()) return {};
  auto matches = [&](char const* key, char type, char const* text) {
    auto found = values.find(key); return found != values.end() && found->second.type == type && found->second.text == text;
  };
  if((type!="desktop"&&type!="web"&&type!="ios")||!matches("schema", 'n', "1") || !matches("configured", 'b', "true") || !matches("type", 's', type.c_str())) return {};
  auto found = values.find("client_id"); if (found == values.end() || found->second.type != 's') return {};
  auto id = found->second.text;
  constexpr std::string_view suffix = ".apps.googleusercontent.com";
  if (id.size() <= suffix.size() || id.size() > 256 || !id.ends_with(suffix) ||
      id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") != id.npos) return {};
  return id;
}
std::string PublishedGoogleDesktopClient(std::string const& json){return PublishedGoogleClient(json,"desktop");}

namespace {
GoogleBrowserResult Rejected() { return {{}, "Google browser sign-in did not complete"}; }
GoogleBrowserResult Checked(std::string proof) {
  while (!proof.empty() && (proof.back() == '\n' || proof.back() == '\r')) proof.pop_back();
  if (proof.empty() || proof.size() > 32768 ||
      std::count(proof.begin(), proof.end(), '.') != 2 ||
      std::any_of(proof.begin(), proof.end(), [](unsigned char c) {
        return !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.');
      })) {
    std::fill(proof.begin(), proof.end(), '\0'); return Rejected();
  }
  return {std::move(proof), {}};
}
#ifdef _WIN32
std::wstring Quote(std::wstring const& value) {
  std::wstring result = L"\"";
  std::size_t slashes = 0;
  for (auto c : value) {
    if (c == L'\\') { ++slashes; continue; }
    if (c == L'\"') result.append(slashes * 2 + 1, L'\\');
    else result.append(slashes, L'\\');
    slashes = 0; result += c;
  }
  result.append(slashes * 2, L'\\'); return result + L'\"';
}
#endif
}
GoogleBrowserResult RunGoogleBrowser(GoogleBrowserOptions const& options,
    std::string const& nonce, std::atomic<bool> const& cancel) {
  std::error_code error;
  if (options.client_id.empty() || !options.python.is_absolute() || !options.helper.is_absolute() ||
      !std::filesystem::is_regular_file(options.python, error) || error ||
      !std::filesystem::is_regular_file(options.helper, error) || error) return Rejected();
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
  return {{}, "Google desktop flow is unavailable on this platform"};
#elif defined(_WIN32)
  SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
  HANDLE read{}, write{};
  if (!CreatePipe(&read, &write, &security, 0)) return Rejected();
  SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
  auto quiet = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING, 0, nullptr);
  if (quiet == INVALID_HANDLE_VALUE) { CloseHandle(read); CloseHandle(write); return Rejected(); }
  auto command = Quote(options.python.wstring()) + L" -I " + Quote(options.helper.wstring()) +
      L" --client-id " + Quote(std::wstring(options.client_id.begin(), options.client_id.end())) +
      L" --nonce " + Quote(std::wstring(nonce.begin(), nonce.end())) + L" --native-pipe";
  STARTUPINFOW startup{}; startup.cb = sizeof(startup); startup.dwFlags = STARTF_USESTDHANDLES;
  startup.hStdInput = quiet; startup.hStdError = quiet; startup.hStdOutput = write;
  PROCESS_INFORMATION process{};
  bool const started = CreateProcessW(options.python.c_str(), command.data(), nullptr, nullptr,
      TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process) != 0;
  CloseHandle(write); CloseHandle(quiet);
  if (!started) { CloseHandle(read); return Rejected(); }
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds{180};
  std::string proof;
  bool finished = false;
  while (!cancel.load() && std::chrono::steady_clock::now() < deadline) {
    DWORD available{};
    if (PeekNamedPipe(read, nullptr, 0, nullptr, &available, nullptr) && available) {
      char buffer[1024]; DWORD received{};
      if (ReadFile(read, buffer, std::min<DWORD>(available, sizeof buffer), &received, nullptr))
        proof.append(buffer, received);
    }
    if (proof.size() > 32768) break;
    if (WaitForSingleObject(process.hProcess, 10) == WAIT_OBJECT_0) { finished = true; break; }
  }
  if (!finished) { TerminateProcess(process.hProcess, 1); WaitForSingleObject(process.hProcess, 5000); }
  else {
    char buffer[1024]; DWORD received{};
    while (ReadFile(read, buffer, sizeof buffer, &received, nullptr) && received)
      proof.append(buffer, received);
  }
  DWORD code{}; GetExitCodeProcess(process.hProcess, &code);
  CloseHandle(read); CloseHandle(process.hThread); CloseHandle(process.hProcess);
  if (!finished || code != 0 || cancel.load()) {
    std::fill(proof.begin(), proof.end(), '\0'); return Rejected();
  }
  return Checked(std::move(proof));
#else
  int output[2]; if (pipe(output) != 0) return Rejected();
  auto const child = fork();
  if (child < 0) { close(output[0]); close(output[1]); return Rejected(); }
  if (child == 0) {
    dup2(output[1], STDOUT_FILENO); close(output[0]); close(output[1]);
    int quiet = open("/dev/null", O_RDWR);
    if (quiet >= 0) { dup2(quiet, STDIN_FILENO); dup2(quiet, STDERR_FILENO); if (quiet > 2) close(quiet); }
    auto const python = options.python.string(), helper = options.helper.string();
    execl(python.c_str(), python.c_str(), "-I", helper.c_str(), "--client-id",
          options.client_id.c_str(), "--nonce", nonce.c_str(), "--native-pipe", static_cast<char*>(nullptr));
    _exit(127);
  }
  close(output[1]); fcntl(output[0], F_SETFL, fcntl(output[0], F_GETFL) | O_NONBLOCK);
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds{180};
  std::string proof; bool finished = false; int status{};
  while (!cancel.load() && std::chrono::steady_clock::now() < deadline) {
    char buffer[1024]; auto count = read(output[0], buffer, sizeof buffer);
    if (count > 0) proof.append(buffer, static_cast<std::size_t>(count));
    if (proof.size() > 32768) break;
    if (waitpid(child, &status, WNOHANG) == child) {
      while ((count = read(output[0], buffer, sizeof buffer)) > 0) proof.append(buffer, static_cast<std::size_t>(count));
      finished = true; break;
    }
    pollfd ready{output[0], POLLIN, 0}; (void)poll(&ready, 1, 10);
  }
  close(output[0]);
  if (!finished) { kill(child, SIGKILL); waitpid(child, &status, 0); }
  if (!finished || !WIFEXITED(status) || WEXITSTATUS(status) != 0 || cancel.load()) {
    std::fill(proof.begin(), proof.end(), '\0'); return Rejected();
  }
  return Checked(std::move(proof));
#endif
}
}
