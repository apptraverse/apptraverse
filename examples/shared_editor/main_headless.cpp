#include "editor_session.h"
#include "editor_telemetry_aether.h"
#include "editor_process_telemetry.h"
#include "editor_model.h"
#include "editor_endpoint.h"

#include <atomic>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

#include "apptraverse/aether_connection.h"
#include "apptraverse/noninteractive_crt.h"

// A separate native replica process, using the same model/session as the UI.
// Publications and command responses are JSON lines for automation. Commands
// that mutate the replica pass an ordered checkpoint before the next command.
namespace {
using namespace apptraverse;
using namespace apptraverse::example::shared_editor;
using Clock = std::chrono::steady_clock;
volatile std::sig_atomic_t interrupted = 0;
void Signal(int) { interrupted = 1; }

struct Options {
  std::filesystem::path profile, replica, script;
  std::string name{"Replica"}, host, mailbox, accounts, email, registration_parent;
  GoogleBrowserOptions google;
  bool create{}, serve{}, register_account{};
  std::uint64_t timeout_ms{30000}, run_for_ms{};
};

char const* Usage() {
  return
      "Usage: shared_editor_headless --profile PATH [--name NAME]\n"
      "       [--replica-store PATH] [--host | --join HOST_UID] [--serve]\n"
      "       [--mailbox MAILBOX_UID] [--registration-parent UID]\n"
      "       [--accounts ACCOUNT_SERVICE_UID] [--email EMAIL] [--register]\n"
      "       [--google-python ABSOLUTE_PATH --google-helper ABSOLUTE_PATH]\n"
      "       [--script FILE] [--timeout-ms N] [--run-for-ms N]\n"
      "\n"
      "The SDK identity is stored in PROFILE; native editor state and pending\n"
      "deliveries default to PROFILE/replica. Existing replicas restore on start.\n"
      "--serve keeps the replica online without stdin, until Ctrl+C/SIGTERM.\n"
      "--script executes UTF-8 command lines; otherwise stdin supplies commands.\n"
      "Login/register uses APPTRAVERSE_EDITOR_PASSWORD, never password arguments.\n"
      "Each publication/command result is one JSON line. No HTTP server is opened.\n"
      "\n"
      "Commands:\n"
      "  host | join HOST_UID | status | text\n"
      "  login EMAIL | register EMAIL | signout | invite EMAIL | wait-signed-in\n"
      "  google-login | google-link (owner-published desktop OAuth client)\n"
      "  set TEXT | insert POSITION TEXT | erase START COUNT\n"
      "  replace START COUNT TEXT | caret START [END] | undo | redo\n"
      "  load FILE | save FILE | checkpoint\n"
      "  export-user DIRECTORY | import-user DIRECTORY | upload-debug RECORD_FILE\n"
      "  wait-ready | wait-room | wait-text TEXT | stop\n"
      "Positions/counts use Unicode scalar values. File paths use the remainder\n"
      "of the line literally; set/replace TEXT may be empty. Commands with\n"
      "multiline text use load FILE. Waits default to 30000 ms.\n"
      "Exit codes: 0 clean stop; 2 usage/command; 3 storage; 4 wait timeout;\n"
      "5 initialization/session failure.\n";
}

bool Number(std::string const& value, std::uint64_t& out) {
  if (value.empty()) return false;
  auto parsed = std::from_chars(value.data(), value.data() + value.size(), out);
  return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size();
}

bool Parse(int argc, char** argv, Options& options) {
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--host") options.create = true;
    else if (arg == "--serve") options.serve = true;
    else if (arg == "--register") options.register_account = true;
    else {
      if (i + 1 >= argc) return false;
      std::string value = argv[++i];
      if (arg == "--profile") options.profile = std::filesystem::u8path(value);
      else if (arg == "--replica-store") options.replica = std::filesystem::u8path(value);
      else if (arg == "--script") options.script = std::filesystem::u8path(value);
      else if (arg == "--name") options.name = std::move(value);
      else if (arg == "--join") options.host = std::move(value);
      else if (arg == "--mailbox") options.mailbox = std::move(value);
      else if (arg == "--registration-parent") options.registration_parent = std::move(value);
      else if (arg == "--accounts") options.accounts = std::move(value);
      else if (arg == "--google-python") options.google.python = std::filesystem::u8path(value);
      else if (arg == "--google-helper") options.google.helper = std::filesystem::u8path(value);
      else if (arg == "--email") options.email = std::move(value);
      else if (arg == "--timeout-ms") {
        if (!Number(value, options.timeout_ms) || options.timeout_ms == 0) return false;
      } else if (arg == "--run-for-ms") {
        if (!Number(value, options.run_for_ms) || options.run_for_ms == 0) return false;
      } else return false;
    }
  }
  if (options.profile.empty() || options.name.empty() ||
      (options.create && !options.host.empty()) ||
      options.timeout_ms > 86400000 || options.run_for_ms > 86400000) return false;
  if (options.replica.empty()) options.replica = options.profile / "replica";
  return true;
}

std::string Json(std::string const& value) {
  constexpr char hex[] = "0123456789abcdef";
  std::string result = "\"";
  for (unsigned char c : value) {
    switch (c) {
      case '"': result += "\\\""; break;
      case '\\': result += "\\\\"; break;
      case '\n': result += "\\n"; break;
      case '\r': result += "\\r"; break;
      case '\t': result += "\\t"; break;
      default:
        if (c < 0x20) {
          result += "\\u00";
          result += hex[c >> 4];
          result += hex[c & 15];
        } else result += static_cast<char>(c);
    }
  }
  return result + '"';
}

void Result(char const* type, std::string const& message) {
  std::cout << "{\"type\":" << Json(type) << ",\"message\":" << Json(message)
            << "}" << std::endl;
}

void Publish(EditorView const& view) {
  std::cout << "{\"type\":\"view\",\"revision\":" << view.revision
      << ",\"uid\":" << Json(view.local_uid) << ",\"ready\":"
      << (view.ready ? "true" : "false") << ",\"in_room\":"
      << (view.in_room ? "true" : "false") << ",\"status\":" << Json(view.status)
      << ",\"can_undo\":"
      << (view.can_undo ? "true" : "false") << ",\"can_redo\":"
      << (view.can_redo ? "true" : "false")
      << ",\"signed_in\":" << (view.signed_in ? "true" : "false")
      << ",\"account_status\":" << Json(view.account_status)
      << ",\"mailbox_stored\":" << view.mailbox_stored
      << ",\"mailbox_delivered\":" << view.mailbox_delivered
      << ",\"participants\":" << view.carets.size() << "}" << std::endl;
}

struct Signals {
  std::mutex mutex;
  std::condition_variable changed;
  std::deque<std::string> commands;
  bool published{}, eof{}, checkpoint_done{}, checkpoint_ok{};
  std::string checkpoint_error;
};

// A detached reader can outlive a signal-driven shutdown, but owns only this
// shared queue, never a model/session pointer. The process has no blocked join.
void ReadInput(std::shared_ptr<Signals> state) {
  for (std::string line; std::getline(std::cin, line);) {
    bool const stop = line == "stop";
    {
      std::lock_guard lock{state->mutex};
      state->commands.push_back(std::move(line));
    }
    state->changed.notify_one();
    if (stop) break;
  }
  { std::lock_guard lock{state->mutex}; state->eof = true; }
  state->changed.notify_one();
}

bool ByteOffsets(std::string const& text, std::vector<std::size_t>& offsets) {
  std::vector<std::uint32_t> scalars;
  if (!DecodeTextUtf8(text, scalars)) return false;
  std::size_t byte = 0;
  offsets.push_back(0);
  for (auto scalar : scalars) {
    byte += scalar < 0x80 ? 1 : scalar < 0x800 ? 2 : scalar < 0x10000 ? 3 : 4;
    offsets.push_back(byte);
  }
  return true;
}

std::string Rest(std::istringstream& line) {
  std::string text;
  std::getline(line, text);
  if (!text.empty() && text.front() == ' ') text.erase(text.begin());
  return text;
}
}  // namespace

int main(int argc, char** argv) {
  apptraverse::EnableNoninteractiveCrt();
  if (argc == 2 && std::string{argv[1]} == "--help") {
    std::cout << Usage();
    return 0;
  }
  Options options;
  if (!Parse(argc, argv, options)) { std::cerr << Usage(); return 2; }
  std::error_code error;
  options.profile = std::filesystem::absolute(options.profile, error);
  if (error) { Result("error", "Cannot resolve profile directory"); return 3; }
  options.replica = std::filesystem::absolute(options.replica, error);
  if (error) { Result("error", "Cannot resolve replica directory"); return 3; }
  std::filesystem::create_directories(options.profile, error);
  if (error) { Result("error", "Cannot create profile directory"); return 3; }
  std::filesystem::create_directories(options.replica, error);
  if (error) { Result("error", "Cannot create replica directory"); return 3; }

  if (!RegisterEditorTelemetryForAether()) { Result("error", "Could not register editor telemetry"); return 5; }
  auto signals = std::make_shared<Signals>();
  if (!options.script.empty()) {
    std::ifstream script{options.script, std::ios::binary};
    if (!script) { Result("error", "Cannot open command script"); return 3; }
    for (std::string line; std::getline(script, line);) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      signals->commands.push_back(std::move(line));
    }
    if (script.bad()) { Result("error", "Cannot read command script"); return 3; }
    signals->eof = true;
  } else if (!options.serve) {
    std::thread{ReadInput, signals}.detach();
  }
  std::signal(SIGINT, Signal);
  std::signal(SIGTERM, Signal);
  EditorProcessTelemetryOwner telemetry_owner{options.profile / "local" / "process-telemetry", options.registration_parent};
  EditorSession session{options.profile, options.name,
      [signals] {
        { std::lock_guard lock{signals->mutex}; signals->published = true; }
        signals->changed.notify_one();
      }, {}, {}, [parent = options.registration_parent](auto const& profile) {
        return MakeAetherConnectionAdapters(profile, kEditorHeadlessClientName, {}, false, true, {}, parent);
      }};
  session.SetReplicaStore(options.replica);
  if (!options.mailbox.empty()) session.ConfigureMailbox(options.mailbox);
  if (!options.accounts.empty()) session.ConfigureAccounts(options.accounts);
  if (!options.google.python.empty() || !options.google.helper.empty()) session.ConfigureGoogle(options.google);
  session.Start();
  auto const started = Clock::now();
  auto deadline = started + std::chrono::milliseconds{options.timeout_ms};
  enum class Wait { None, Ready, Room, Text, Checkpoint, SignIn, Invite, Google };
  Wait waiting = Wait::Ready;
  std::uint64_t google_revision{};
  bool google_linking{};
  std::string expected_text, previous_invite;
  bool initial_action = options.create || !options.host.empty();
  bool initial_auth = !options.email.empty();
  bool was_ready = false;
  bool running = true;
  int exit_code = 0;
  std::uint64_t published_revision = std::numeric_limits<std::uint64_t>::max();

  auto checkpoint = [&] {
    {
      std::lock_guard lock{signals->mutex};
      signals->checkpoint_done = false;
      signals->checkpoint_error.clear();
    }
    session.Checkpoint([signals](bool ok) {
      {
        std::lock_guard lock{signals->mutex};
        signals->checkpoint_done = true;
        signals->checkpoint_ok = ok;
      }
      signals->changed.notify_one();
    });
    waiting = Wait::Checkpoint;
    deadline = Clock::now() + std::chrono::milliseconds{options.timeout_ms};
  };

  while (running && !interrupted) {
    {
      std::unique_lock lock{signals->mutex};
      signals->changed.wait_for(lock, std::chrono::milliseconds{100}, [&] {
        return signals->published || signals->checkpoint_done ||
            (waiting == Wait::None && (!signals->commands.empty() ||
                                       (signals->eof && !options.serve)));
      });
      signals->published = false;
    }
    auto view = session.View();
    if (view.revision != published_revision) {
      Publish(view);
      published_revision = view.revision;
    }
    if (view.ready) was_ready = true;
    else if (was_ready) {
      Result("error", "Session stopped accepting commands: " + view.status);
      exit_code = 5;
      break;
    }
    if (options.run_for_ms && Clock::now() - started >=
        std::chrono::milliseconds{options.run_for_ms}) {
      if (!was_ready) exit_code = 5;
      break;
    }

    bool ready = waiting == Wait::None ||
        (waiting == Wait::Ready && view.ready) ||
        (waiting == Wait::Room && view.in_room) ||
        (waiting == Wait::SignIn && view.signed_in) ||
        (waiting == Wait::Google && view.revision > google_revision && !view.account_busy &&
            view.signed_in && view.account_status == (google_linking ? "Google account linked" : "Signed in")) ||
        (waiting == Wait::Invite && !view.invite.empty() && view.invite != previous_invite) ||
        (waiting == Wait::Text && view.text == expected_text);
    if (waiting == Wait::Checkpoint) {
      std::lock_guard lock{signals->mutex};
      ready = signals->checkpoint_done;
      if (ready && !signals->checkpoint_ok) {
        Result("error", signals->checkpoint_error.empty() ?
            "Replica checkpoint failed" : signals->checkpoint_error); exit_code = 3; break;
      }
      if (ready) signals->checkpoint_done = false;
    }
    if (!ready) {
      if (Clock::now() >= deadline) {
        Result("error", waiting == Wait::Ready ? "Session initialization timed out" :
                    "Command wait timed out");
        exit_code = waiting == Wait::Ready ? 5 : 4;
        break;
      }
      continue;
    }
    if (waiting == Wait::Invite) {
      auto path = options.profile / "invitation.txt";
      std::ofstream invitation{path, std::ios::binary};
      invitation << view.invite << '\n';
      invitation.close();
      std::error_code permissions;
      std::filesystem::permissions(path, std::filesystem::perms::owner_read |
          std::filesystem::perms::owner_write, permissions);
      if (!invitation || permissions) {
        Result("error", "Could not save the private invitation"); exit_code = 3; break;
      }
      Result("invite", "Saved to the private profile invitation.txt");
    }
    waiting = Wait::None;
    if (initial_auth && (!view.signed_in || view.account_email != options.email)) {
      auto password = std::getenv("APPTRAVERSE_EDITOR_PASSWORD");
      if (!password || !*password || options.accounts.empty()) {
        Result("error", "Authentication requires --accounts and APPTRAVERSE_EDITOR_PASSWORD");
        exit_code = 2; break;
      }
      initial_auth = false;
      session.Authenticate(options.register_account, options.email, password);
      waiting = Wait::SignIn;
      deadline = Clock::now() + std::chrono::milliseconds{options.timeout_ms};
      continue;
    }
    initial_auth = false;
    if (initial_action && view.signed_in) {
      initial_action = false;
      if (!view.in_room) {
        if (options.create) session.CreateRoom();
        else session.JoinRoom(options.host);
        waiting = Wait::Room;
        deadline = Clock::now() + std::chrono::milliseconds{options.timeout_ms};
        continue;
      }
    }

    std::string command;
    {
      std::lock_guard lock{signals->mutex};
      if (signals->commands.empty()) {
        if (signals->eof && !options.serve) running = false;
        continue;
      }
      command = std::move(signals->commands.front());
      signals->commands.pop_front();
    }
    if (command.empty() || command.front() == '#') continue;
    std::istringstream line{command};
    std::string verb;
    line >> verb;
    if (verb == "stop") { running = false; continue; }
    if (verb == "status") { Publish(view); continue; }
    if (verb == "text") { Result("text", view.text); continue; }
    if (verb == "login" || verb == "register") {
      auto email = Rest(line);
      auto password = std::getenv("APPTRAVERSE_EDITOR_PASSWORD");
      if (options.accounts.empty() || email.empty() || !password || !*password) {
        Result("error", "Authentication requires --accounts, EMAIL and APPTRAVERSE_EDITOR_PASSWORD");
        exit_code = 2; break;
      }
      session.Authenticate(verb == "register", std::move(email), password);
      waiting = Wait::SignIn;
      deadline = Clock::now() + std::chrono::milliseconds{options.timeout_ms};
      continue;
    }
    if (verb == "google-login" || verb == "google-link") {
      if (options.accounts.empty() || !options.google.python.is_absolute() || !options.google.helper.is_absolute() ||
          (verb == "google-link" && !view.signed_in)) {
        Result("error", "Google requires --accounts and absolute --google-python/--google-helper; link requires sign-in");
        exit_code = 2; break;
      }
      google_revision = view.revision;
      google_linking = verb == "google-link";
      session.LoginWithGoogle(google_linking); waiting = Wait::Google;
      deadline = Clock::now() + std::chrono::milliseconds{options.timeout_ms};
      continue;
    }
    if (verb == "signout") { session.SignOut(); checkpoint(); continue; }
    if (verb == "wait-ready" || verb == "wait-room" || verb == "wait-text" || verb == "wait-signed-in") {
      waiting = verb == "wait-ready" ? Wait::Ready :
                verb == "wait-room" ? Wait::Room :
                verb == "wait-signed-in" ? Wait::SignIn : Wait::Text;
      if (waiting == Wait::Text) expected_text = Rest(line);
      deadline = Clock::now() + std::chrono::milliseconds{options.timeout_ms};
      continue;
    }
    if (verb == "host" || verb == "join") {
      if (!view.signed_in) { Result("error", "Sign in before creating or joining a document"); exit_code = 2; break; }
      if (view.in_room) { Result("error", "Replica already belongs to a document"); exit_code = 2; break; }
      if (verb == "host") session.CreateRoom();
      else {
        auto host = Rest(line);
        if (host.empty()) { Result("error", "join requires host UID"); exit_code = 2; break; }
        session.JoinRoom(std::move(host));
      }
      waiting = Wait::Room;
      deadline = Clock::now() + std::chrono::milliseconds{options.timeout_ms};
      continue;
    }
    if (verb == "checkpoint") { checkpoint(); continue; }
    if (verb == "upload-debug") {
      auto path = Rest(line); EditorDebugRecord record;
      if (!view.signed_in || path.empty() || !ReadEditorDebugRecord(std::filesystem::u8path(path), record)) {
        Result("error", "Diagnostic upload requires sign-in and a valid native recording file"); exit_code = 2; break;
      }
      { std::lock_guard lock{signals->mutex}; signals->checkpoint_done = false; signals->checkpoint_error.clear(); }
      session.SendDebugRecord(std::move(record), [signals](bool accepted) {
        { std::lock_guard lock{signals->mutex}; signals->checkpoint_done = true; signals->checkpoint_ok = accepted;
          if (!accepted) signals->checkpoint_error = "Diagnostic upload was not accepted"; }
        signals->changed.notify_one();
      });
      waiting = Wait::Checkpoint; deadline = Clock::now() + std::chrono::milliseconds{options.timeout_ms};
      continue;
    }
    if (verb == "export-user" || verb == "import-user") {
      auto path = Rest(line);
      if (path.empty()) { Result("error", "USER transfer requires a directory"); exit_code = 2; break; }
      {
        std::lock_guard lock{signals->mutex};
        signals->checkpoint_done = false;
        signals->checkpoint_error.clear();
      }
      auto completed = [signals](bool ok, std::string error) {
        {
          std::lock_guard lock{signals->mutex};
          signals->checkpoint_done = true;
          signals->checkpoint_ok = ok;
          signals->checkpoint_error = std::move(error);
        }
        signals->changed.notify_one();
      };
      if (verb == "export-user") session.ExportUser(std::filesystem::u8path(path), std::move(completed));
      else session.ImportUser(std::filesystem::u8path(path), std::move(completed));
      waiting = Wait::Checkpoint;
      deadline = Clock::now() + std::chrono::milliseconds{options.timeout_ms};
      continue;
    }
    if (!view.in_room) { Result("error", "Create or join a document first"); exit_code = 2; break; }
    if (verb == "invite") {
      auto email = Rest(line);
      if (email.empty()) { Result("error", "invite requires the allowed account email"); exit_code = 2; break; }
      previous_invite = view.invite;
      session.CreateInvite(std::move(email));
      waiting = Wait::Invite;
      deadline = Clock::now() + std::chrono::milliseconds{options.timeout_ms};
      continue;
    }
    if (verb == "save") {
      auto path = Rest(line);
      std::ofstream file{std::filesystem::u8path(path), std::ios::binary};
      file.write(view.text.data(), static_cast<std::streamsize>(view.text.size()));
      file.close();
      if (!file) { Result("error", "Cannot save text file"); exit_code = 3; break; }
      Result("saved", path);
      continue;
    }
    if (verb == "undo" || verb == "redo") {
      if (verb == "undo" && view.can_undo) session.Undo();
      else if (verb == "redo" && view.can_redo) session.Redo();
      else { Result("error", "No matching own edit in history"); exit_code = 2; break; }
      checkpoint();
      continue;
    }
    if (verb == "caret") {
      std::string a, b, extra;
      line >> a >> b >> extra;
      std::uint64_t start{}, end{};
      std::vector<std::size_t> offsets;
      if (!Number(a, start) || (!b.empty() && !Number(b, end)) ||
          !extra.empty() || !ByteOffsets(view.text, offsets) ||
          start >= offsets.size() || (!b.empty() && end >= offsets.size())) {
        Result("error", "Invalid scalar caret range"); exit_code = 2; break;
      }
      session.MoveCaret(view.revision, start, b.empty() ? start : end);
      checkpoint();
      continue;
    }
    std::string next;
    if (verb == "load") {
      auto path = Rest(line);
      std::ifstream file{std::filesystem::u8path(path), std::ios::binary};
      if (!file) { Result("error", "Cannot open text file"); exit_code = 3; break; }
      std::ostringstream contents;
      contents << file.rdbuf();
      if (file.bad()) { Result("error", "Cannot read text file"); exit_code = 3; break; }
      next = contents.str();
    } else if (verb == "set") next = Rest(line);
    else if (verb == "insert" || verb == "erase" || verb == "replace") {
      std::string a, b;
      line >> a;
      if (verb != "insert") line >> b;
      std::uint64_t start{}, count{};
      std::vector<std::size_t> offsets;
      if (!Number(a, start) || (verb != "insert" && !Number(b, count)) ||
          !ByteOffsets(view.text, offsets) || start >= offsets.size() ||
          count > offsets.size() - 1 - start) {
        Result("error", "Invalid scalar edit range"); exit_code = 2; break;
      }
      auto inserted = Rest(line);
      if (verb == "erase" && !inserted.empty()) {
        Result("error", "erase accepts only START COUNT"); exit_code = 2; break;
      }
      next = view.text.substr(0, offsets[start]) + inserted +
             view.text.substr(offsets[start + count]);
    } else {
      Result("error", "Unknown command: " + verb); exit_code = 2; break;
    }
    std::vector<std::uint32_t> scalars;
    if (!DecodeTextUtf8(next, scalars)) {
      Result("error", "Text must be valid UTF-8"); exit_code = 2; break;
    }
    if (next != view.text) {
      session.EditText(view.revision, std::move(next));
      checkpoint();
    }
  }
  session.Stop();
  Result("stopped", interrupted ? "signal" : "completed");
  return exit_code;
}
