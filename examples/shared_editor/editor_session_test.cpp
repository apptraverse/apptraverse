#include "editor_session.h"
#include "editor_endpoint.h"
#include "editor_push_local.h"
#include "editor_mailbox.h"
#include "editor_transfer.h"
#include "editor_model.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <future>
#include <fstream>
#include <iostream>
#include <iterator>
#include <source_location>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>
#include <utility>

#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/telemetry.h"
#include "apptraverse/application_model_runtime.h"
#include "aether-tele/raw/decode.h"
#ifdef _WIN32
#  include <windows.h>
#else
#  include <sys/wait.h>
#  include <unistd.h>
#endif

using namespace apptraverse;
using namespace apptraverse::example::shared_editor;
using namespace std::chrono_literals;

namespace {
std::function<void()> timeout_diagnostics;
#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::cerr << "CHECK failed: " #condition << " at " << __FILE__ << ':'     \
                << __LINE__ << '\n';                                           \
      std::exit(1);                                                            \
    }                                                                          \
  } while (false)

template <class F>
void Until(F ready,std::source_location location=std::source_location::current()) {
  auto const limit = std::chrono::steady_clock::now() + 15s;
  while (!ready()) {
    if(std::chrono::steady_clock::now()>=limit){std::cerr<<"Timed out at "<<location.file_name()<<':'<<location.line()<<'\n';if(timeout_diagnostics)timeout_diagnostics();std::exit(1);}
    std::this_thread::sleep_for(5ms);
  }
}

// The same worker-affine transport contract used by the real SDK adapter.
// Frames cross queues as owned bytes; no document or session pointers travel.
struct Hub {
  struct Packet { std::string source; std::vector<std::uint8_t> bytes; };
  std::mutex mutex;
  std::map<std::string, std::deque<Packet>> inbox;
  std::set<std::string> blocked;
  std::set<std::string> dormant;
  std::set<std::string> failed;
  std::map<std::string, unsigned> connections;
  bool hold{}, reverse{}, duplicate{};
  void Hold(bool value) { std::lock_guard lock{mutex}; hold = value; }
  void Block(std::string uid, bool value) {
    std::lock_guard lock{mutex};
    if (value) blocked.insert(std::move(uid)); else blocked.erase(uid);
  }
};
class Transport final : public IConnectionTransport {
 public:
  Transport(Hub& hub, std::string uid) : hub_{hub}, uid_{std::move(uid)} {
    std::lock_guard lock{hub_.mutex}; ++hub_.connections[uid_];
  }
  void SetReceiver(Receiver receiver) override { receiver_ = std::move(receiver); }
  bool Send(std::string const& destination,
            std::vector<std::uint8_t> const& bytes) override {
    std::lock_guard lock{hub_.mutex};
    if (hub_.blocked.contains(uid_) || hub_.blocked.contains(destination) ||
        hub_.failed.contains(uid_) || hub_.failed.contains(destination)) return false;
    hub_.inbox[destination].push_back({uid_, bytes});
    if (hub_.duplicate) hub_.inbox[destination].push_back({uid_, bytes});
    return true;
  }
  LinkAvailability Availability(std::string const&) const override {
    return LinkAvailability::Unknown;
  }
  void Service(ConnectionTime) override {
    std::deque<Hub::Packet> pending;
    bool reverse;
    {
      std::lock_guard lock{hub_.mutex};
      if (hub_.hold || hub_.blocked.contains(uid_) || hub_.dormant.contains(uid_) ||
          hub_.failed.contains(uid_)) return;
      pending.swap(hub_.inbox[uid_]); reverse = hub_.reverse;
    }
    while (!pending.empty()) {
      auto packet = reverse ? std::move(pending.back()) : std::move(pending.front());
      if (reverse) pending.pop_back(); else pending.pop_front();
      if (receiver_) receiver_(packet.source, packet.bytes);
    }
  }
  void NetworkChanged(NetworkObservation) override {}
  bool Ready() const override {
    std::lock_guard lock{hub_.mutex};
    return !hub_.dormant.contains(uid_) && !hub_.failed.contains(uid_);
  }
  TransportPhase Phase() const override {
    std::lock_guard lock{hub_.mutex};
    if (hub_.failed.contains(uid_)) return TransportPhase::Failed;
    return hub_.dormant.contains(uid_) ? TransportPhase::Starting : TransportPhase::Connected;
  }
  std::string const& EndpointId() const override { return uid_; }
  std::string Name() const override { return "editor-memory-test"; }
  bool WatchPeer(std::string const& uid) override { return !uid.empty(); }
 private:
  Hub& hub_;
  std::string uid_;
  Receiver receiver_;
};
class Presence final : public IPresenceSource {
 public:
  void Service(ConnectionTime) override {}
  void NetworkChanged(NetworkObservation) override {}
  void Watch(PresenceTarget) override {}
  void Unwatch(PresenceTarget const&) override {}
  std::vector<PresenceReading> Observations() const override { return {}; }
};

// Explicit isolated authority dependency. Production always uses the account
// service's endpoint/app-scoped verifier; no environment or test-admin bypass.
struct Authority {
  struct Identity { std::string uid, email; };
  struct Invite { ae::ObjId document; std::string email; };
  struct Grant { ae::ObjId document; Identity identity; };
  std::mutex mutex;
  unsigned sequence{};
  std::map<std::string, Identity> tokens;
  std::map<ae::ObjId, std::string> owners;
  std::map<std::string, Invite> invites;
  std::map<std::string, Grant> grants;
  bool interrupt_next_claim{}, interrupt_next_admission{};
  unsigned debug_attempts{};
  std::vector<std::string> debug_ids;
  unsigned enrollment_attempts{};
  std::vector<std::string> enrolled_build;
  std::map<std::string,std::string> google_nonces;
  std::vector<std::string> google_types;
  unsigned google_finishes{};
};
class Accounts final : public IEditorAccounts {
 public:
  Accounts(Authority& authority, std::string uid) : authority_{authority}, uid_{std::move(uid)} {}
  void Service(std::uint64_t) override {}
  void Authenticate(bool, std::string email, std::string password, Completion done) override {
    AccountResult result;
    {
      std::lock_guard lock{authority_.mutex};
      if (password == "isolated-test-password") {
        result = {true, "test-session-" + uid_, {}};
        authority_.tokens[result.value] = {uid_, std::move(email)};
      } else result.error = "Invalid email or password";
    }
    done(std::move(result));
  }
  void Identity(std::string token, Completion done) override {
    AccountResult result;
    {
      std::lock_guard lock{authority_.mutex};
      auto found = authority_.tokens.find(token);
      if (found != authority_.tokens.end() && found->second.uid == uid_)
        result = {true, found->second.email, {}};
      else result.error = "Sign in required";
    }
    done(std::move(result));
  }
  void OwnDocument(std::string token, ae::ObjId document, Completion done) override {
    AccountResult result;
    {
      std::lock_guard lock{authority_.mutex};
      auto found = authority_.tokens.find(token);
      if (found != authority_.tokens.end() && found->second.uid == uid_ &&
          (!authority_.owners.contains(document) || authority_.owners[document] == uid_)) {
        authority_.owners[document] = uid_; result.ok = true;
      } else result.error = "Document ownership rejected";
    }
    done(std::move(result));
  }
  void UploadDiagnostic(std::string token,EditorDebugRecord record,Completion done) override {
    AccountResult result;
    {
      std::lock_guard lock{authority_.mutex};
      auto account=authority_.tokens.find(token);
      if(account!=authority_.tokens.end()&&account->second.uid==uid_){
        authority_.debug_ids.push_back(record.id);
        result=++authority_.debug_attempts==1?AccountResult{false,{},"Transient isolated diagnostic failure"}:AccountResult{true,record.id,{}};
      }else result.error="Sign in required";
    }
    done(std::move(result));
  }
  void EnrollTelemetry(std::string token,std::string platform,std::string release,std::string product,std::string commit,std::string build_id,Completion done) override {
    AccountResult result;
    {
      std::lock_guard lock{authority_.mutex};auto found=authority_.tokens.find(token);
      if(found!=authority_.tokens.end()&&found->second.uid==uid_){
        ++authority_.enrollment_attempts;authority_.enrolled_build={uid_,std::move(platform),std::move(release),std::move(product),std::move(commit),std::move(build_id)};result.ok=true;
      }else result.error="Sign in required";
    }
    done(std::move(result));
  }
  void GooglePublicConfigFor(std::string type,Completion done) override {
    {std::lock_guard lock{authority_.mutex};authority_.google_types.push_back(type);}
    done({type=="web","{\"schema\":1,\"configured\":true,\"type\":\"web\",\"client_id\":\"isolated-web.apps.googleusercontent.com\",\"generation\":1}",type=="web"?"":"Wrong Google client type"});
  }
  void GoogleChallengeFor(std::string type,bool link,std::string token,Completion done) override {
    AccountResult result;
    {std::lock_guard lock{authority_.mutex};authority_.google_types.push_back(type);
      auto known = authority_.tokens.find(token);
      if(type=="web"&&(!link||(known!=authority_.tokens.end()&&known->second.uid==uid_))){result.ok=true;result.value="isolated-nonce-"+uid_+"-"+std::to_string(++authority_.sequence);authority_.google_nonces[uid_]=result.value;}
      else result.error="Wrong Google challenge type";}
    done(std::move(result));
  }
  void GoogleFinish(bool link,std::string token,std::string nonce,std::string proof,Completion done) override {
    AccountResult result;
    {std::lock_guard lock{authority_.mutex};++authority_.google_finishes;
      auto known = authority_.tokens.find(token);
      if((!link||(known!=authority_.tokens.end()&&known->second.uid==uid_))&&
         authority_.google_nonces[uid_]==nonce&&proof=="isolated-proof:"+nonce){
        result={true,"PRIVATE_GOOGLE_SESSION_"+uid_,{}};
        auto email = link ? known->second.email : "google@example.test";
        authority_.tokens[result.value]={uid_,std::move(email)};authority_.google_nonces.erase(uid_);
      }else result.error="Google proof rejected";}
    done(std::move(result));
  }
  void Invite(std::string token, ae::ObjId document, std::string email, Completion done) override {
    AccountResult result;
    {
      std::lock_guard lock{authority_.mutex};
      if (authority_.tokens.contains(token) && authority_.tokens[token].uid == uid_ &&
          authority_.owners[document] == uid_) {
        result = {true, "invite-" + std::to_string(++authority_.sequence), {}};
        authority_.invites[result.value] = {document, std::move(email)};
      } else result.error = "Invitation rejected";
    }
    done(std::move(result));
  }
  void Claim(std::string token, ae::ObjId document, std::string host,
             std::string invitation, Completion done) override {
    AccountResult result;
    {
      std::lock_guard lock{authority_.mutex};
      auto account = authority_.tokens.find(token);
      auto invite = authority_.invites.find(invitation);
      if (std::exchange(authority_.interrupt_next_claim, false))
        result = {false, {}, "Account service unavailable", true};
      else if (account != authority_.tokens.end() && account->second.uid == uid_ &&
          invite != authority_.invites.end() && invite->second.document == document &&
          invite->second.email == account->second.email && authority_.owners[document] == host) {
        result = {true, "grant-" + std::to_string(++authority_.sequence), {}};
        authority_.grants[result.value] = {document, account->second};
      } else result.error = "Invitation rejected";
    }
    done(std::move(result));
  }
  void Admit(std::string token, ae::ObjId document, std::string peer,
             std::string grant, Completion done) override {
    AccountResult result;
    {
      std::lock_guard lock{authority_.mutex};
      auto found = authority_.grants.find(grant);
      if (std::exchange(authority_.interrupt_next_admission, false))
        result = {false, {}, "Account service unavailable", true};
      else if (authority_.tokens.contains(token) && authority_.tokens[token].uid == uid_ &&
          authority_.owners[document] == uid_ && found != authority_.grants.end() &&
          found->second.document == document && found->second.identity.uid == peer)
        result = {true, found->second.identity.email, {}};
      else result.error = "Admission rejected";
    }
    done(std::move(result));
  }
 private:
  Authority& authority_;
  std::string uid_;
};

void Checkpoint(EditorSession& session) {
  std::promise<bool> completed;
  auto ready = completed.get_future();
  session.Checkpoint([&](bool ok) { completed.set_value(ok); });
  CHECK(ready.wait_for(15s) == std::future_status::ready && ready.get());
}

struct Fixture {
  Hub hub;
  Authority authority;
  std::filesystem::path directory;
  bool use_mailbox{};
  std::mutex mailbox_mutex;
  std::unique_ptr<Transport> mailbox_transport;
  std::unique_ptr<EditorMailboxService> mailbox;
  std::atomic<bool> stop_mailbox{};
  std::thread mailbox_worker;
  std::atomic<unsigned> notifications{};
  std::unique_ptr<EditorSession> a, b, c;
  explicit Fixture(bool enable_mailbox = false) : use_mailbox{enable_mailbox} {
    timeout_diagnostics = [this] { DiagnoseTimeout(); };
    auto const temporary = std::filesystem::absolute(std::filesystem::temp_directory_path());
    directory = temporary / ("apptraverse-editor-session-" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(directory.is_absolute() &&
          std::filesystem::equivalent(directory.parent_path(), temporary));
    CHECK(!std::filesystem::exists(directory));
    if (use_mailbox) {
      mailbox_transport = std::make_unique<Transport>(hub, "MAILBOX");
      RestartMailbox();
      mailbox_worker = std::thread{[this] {
        while (!stop_mailbox.load()) {
          auto const time = ReadConnectionTime();
          {
            std::lock_guard lock{mailbox_mutex};
            mailbox_transport->Service(time);
            mailbox->Service(time.monotonic_us);
            CHECK(!mailbox->failed());
          }
          std::this_thread::sleep_for(5ms);
        }
      }};
    }
    a = Make("A", "Alice"); b = Make("B", "Bob"); c = Make("C", "Carol");
    a->Start(); b->Start(); c->Start();
    Until([&] { return a->View().ready && b->View().ready && c->View().ready; });
    Login(*a, "a@example.test"); Login(*b, "b@example.test"); Login(*c, "c@example.test");
    a->CreateRoom();
    Until([&] { return a->View().in_room; });
    b->JoinRoom(Invite("b@example.test"));
    Until([&] { return b->View().in_room; });
    c->JoinRoom(Invite("c@example.test"));
    Until([&] { return c->View().in_room; });
    Until([&] {
      return a->View().carets.size() == 3 && b->View().carets.size() == 3 &&
             c->View().carets.size() == 3;
    });
  }
  ~Fixture() {
    timeout_diagnostics = {};
    c->Stop(); b->Stop(); a->Stop();
    stop_mailbox.store(true);
    if (mailbox_worker.joinable()) mailbox_worker.join();
    mailbox.reset(); mailbox_transport.reset();
    // Only remove this fixture's unique, verified absolute temporary directory.
    auto const temporary = std::filesystem::absolute(std::filesystem::temp_directory_path());
    CHECK(directory.is_absolute() &&
          std::filesystem::equivalent(directory.parent_path(), temporary));
    CHECK(directory.filename().string().starts_with("apptraverse-editor-session-"));
    std::filesystem::remove_all(directory);
  }
  std::unique_ptr<EditorSession> Make(std::string uid, std::string name) {
    auto session = std::make_unique<EditorSession>(directory / uid, std::move(name),
        [&] { ++notifications; }, EditorSession::PrepareProfile{},
        EditorSession::FlushProfile{}, [this, uid](auto const&) {
          return ConnectionAdapters{std::make_unique<Transport>(hub, uid),
                                      std::make_unique<Presence>()};
        });
    if (use_mailbox) session->ConfigureMailbox("MAILBOX");
    session->SetAccountsFactory([this](IConnectionTransport& transport, auto const&) {
      return std::make_unique<Accounts>(authority, transport.EndpointId());
    });
    return session;
  }
  void Login(EditorSession& session, std::string email) {
    session.Authenticate(false, std::move(email), "isolated-test-password");
    Until([&] { return session.View().signed_in; });
  }
  std::string Invite(std::string email) {
    auto const previous = a->View().invite;
    a->CreateInvite(std::move(email));
    Until([&] { return !a->View().invite.empty() && a->View().invite != previous; });
    return a->View().invite;
  }
  void RestartMailbox() {
    std::lock_guard lock{mailbox_mutex};
    bool const restoring = static_cast<bool>(mailbox);
    auto const previous = restoring ? mailbox->Stats() : MailboxStats{};
    mailbox.reset();
    mailbox = std::make_unique<EditorMailboxService>(*mailbox_transport,
                                                     directory / "mailbox-store");
    CHECK(!mailbox->failed());
    if (restoring) CHECK(mailbox->Stats() == previous);
  }
  MailboxStats ServiceStats() {
    std::lock_guard lock{mailbox_mutex};
    return mailbox->Stats();
  }
  void Equal(std::string const& text) {
    Until([&] { return a->View().text == text && b->View().text == text &&
                       c->View().text == text; });
  }
  void DiagnoseTimeout() {
    // Only this synthetic fixture installs a dump capability. Do not serialize
    // SessionRoot, credentials, transport payloads or ordinary user profiles.
    hub.Hold(true);
    std::ofstream log{directory / "seeded-replica-diagnostics.txt"};
    for(auto* session : {a.get(), b.get(), c.get()}) {
      if(!session)continue;
      auto const view=session->View();
      std::promise<std::string> completed;auto ready=completed.get_future();
      session->InspectReplica([&completed](Document const* document,std::size_t rejected) {
        std::ostringstream out;out<<"rejected "<<rejected<<'\n';
        if(document) {
          auto atom=[&](AtomId id){out<<id.operation.id()<<':'<<id.offset;};
          out<<"document "<<document->obj_id.id()<<" lamport "<<document->max_lamport<<" text "<<document->TextUtf8()<<'\n';
          for(auto const& r:document->journal)out<<"journal "<<r.event.id().id()<<" timestamp "<<r.order.timestamp_us<<'\n';
          for(auto const& e:document->edits){out<<"edit "<<e.id.id()<<" author "<<e.author_uid<<" lamport "<<e.lamport<<" erased";for(auto id:e.erased){out<<' ';atom(id);}out<<'\n';}
          for(auto const& t:document->toggles)out<<"toggle "<<t.id.id()<<" target "<<t.target.id()<<" author "<<t.author_uid<<" lamport "<<t.lamport<<" enabled "<<t.enabled<<'\n';
          for(auto const& a:document->atoms){out<<"atom ";atom(a.id);out<<" after ";atom(a.after);out<<" lamport "<<a.lamport<<" scalar "<<a.scalar<<'\n';}
          if(document->local_state.is_valid()) {
            auto const& state=*document->local_state;
            out<<"floor "<<state.timestamp_floor<<" checkpoint "<<state.checkpoint_us<<'\n';
            for(auto const& s:state.stream_events)out<<"stamp "<<s.event_id.id()<<" author "<<s.author_uid<<" index "<<s.index<<" timestamp "<<s.timestamp_us<<'\n';
            for(auto const& p:state.peers){out<<"peer "<<p->link->endpoint_uid<<" initial "<<p->initial_complete<<" coverage "<<p->coverage_confirmed<<" delivered";for(auto id:p->delivered_events)out<<' '<<id.id();out<<'\n';
              for(auto const& s:p->acknowledged_streams)out<<"ack "<<s.author_uid<<' '<<s.index<<' '<<s.timestamp_us<<'\n';
              for(auto const& packet:p->pending_packets)out<<"pending "<<packet.packet_id.id()<<" event "<<packet.event_id.id()<<" initial "<<packet.initial<<" progress "<<packet.progress<<" author "<<packet.stamp.author_uid<<" index "<<packet.stamp.index<<" timestamp "<<packet.stamp.timestamp_us<<'\n';
            }
          }
        }
        completed.set_value(out.str());
      });
      log<<"REPLICA "<<view.local_uid<<" revision "<<view.revision<<" view "<<view.text<<" status "<<view.status<<'\n';
      if(ready.wait_for(5s)==std::future_status::ready)log<<ready.get();
      else {std::cerr<<"Diagnostic worker unavailable\n";std::_Exit(1);}
    }
    log.close();std::cerr<<"Seeded-only diagnostics: "<<(directory / "seeded-replica-diagnostics.txt")<<'\n';
  }
};

void TestThreeParticipantsRapidEditsAndCarets() {
  Fixture fixture;
  fixture.hub.Hold(true);
  auto const initial = fixture.a->View().revision;
  fixture.a->EditText(initial, "a", 1);
  fixture.a->EditText(initial, "ab", 2);
  fixture.a->EditText(initial, "abc", 3);
  Checkpoint(*fixture.a);
  CHECK(fixture.a->View().text == "abc");
  CHECK(fixture.a->View().edit_sequence == 3);
  {
    std::lock_guard lock{fixture.hub.mutex};
    fixture.hub.reverse = fixture.hub.duplicate = true;
  }
  fixture.hub.Hold(false);
  fixture.Equal("abc");
  fixture.b->MoveCaret(fixture.b->View().revision, 1, 2);
  Until([&] {
    auto const view = fixture.a->View();
    return std::any_of(view.carets.begin(), view.carets.end(), [](auto const& caret) {
      return caret.uid == "B" && caret.name == "Bob" && caret.start == 1 && caret.end == 2;
    });
  });
  fixture.c->MoveCaret(fixture.c->View().revision, 3, 3);
  Until([&] {
    auto const view = fixture.b->View();
    return std::any_of(view.carets.begin(), view.carets.end(), [](auto const& caret) {
      return caret.uid == "C" && caret.name == "Carol" && caret.start == 3;
    });
  });
  std::cout << "PASS three-participant admission, rapid edits, duplicate/reverse wire and named carets\n";
}

void TestStaleNativeObservationAndSelectiveUndo() {
  Fixture fixture;
  fixture.a->EditText(fixture.a->View().revision, "xy");
  fixture.Equal("xy");
  fixture.hub.Hold(true);
  auto const original_b = fixture.b->View().revision;
  fixture.b->EditText(original_b, "xBy");
  Checkpoint(*fixture.b);
  fixture.a->Undo();
  Checkpoint(*fixture.a);
  CHECK(fixture.a->View().text.empty());
  fixture.hub.Hold(false);
  fixture.Equal("B");
  fixture.a->Redo();
  fixture.Equal("xBy");

  // B's old native control has not observed A's later remote insertion. Editing
  // its own previous input must keep that remote insertion in the document.
  fixture.hub.Hold(true);
  auto const old_a = fixture.a->View().revision;
  auto const old_c = fixture.c->View().revision;
  fixture.a->EditText(old_a, "xABy");
  fixture.c->EditText(old_c, "xBCy");
  Checkpoint(*fixture.a); Checkpoint(*fixture.c);
  fixture.hub.Hold(false);
  Until([&] { return fixture.a->View().text == fixture.b->View().text &&
                     fixture.a->View().text == fixture.c->View().text; });
  auto const merged = fixture.a->View().text;
  CHECK(merged.find('A') != std::string::npos && merged.find('C') != std::string::npos);
  fixture.b->EditText(original_b, "xBDy");
  Until([&] { return fixture.a->View().text == fixture.b->View().text &&
                     fixture.a->View().text == fixture.c->View().text &&
                     fixture.a->View().text.find('D') != std::string::npos; });
  CHECK(fixture.a->View().text.find('A') != std::string::npos);
  CHECK(fixture.a->View().text.find('C') != std::string::npos);
  std::cout << "PASS selective author undo/redo and stale native observations retain remote edits\n";
}

void TestDurableOfflineRestoreAndJoinSnapshot() {
  Fixture fixture;
  fixture.a->EditText(fixture.a->View().revision, "base");
  fixture.Equal("base");
  fixture.hub.Block("B", true);
  fixture.b->EditText(fixture.b->View().revision, "base\xF0\x9F\x98\x80");
  Checkpoint(*fixture.b);
  CHECK(fixture.a->View().text == "base");
  fixture.b->Stop();
  fixture.b.reset();
  CHECK(std::filesystem::is_regular_file(EditorReplicaCheckpointDirectory(fixture.directory / "B/replica") / "user.bin"));
  fixture.b = fixture.Make("B", "Bob");
  fixture.b->Start();
  Until([&] { return fixture.b->View().ready && fixture.b->View().in_room; });
  CHECK(fixture.b->View().text == "base\xF0\x9F\x98\x80");
  CHECK(fixture.b->View().can_undo);
  fixture.hub.Block("B", false);
  fixture.Equal("base\xF0\x9F\x98\x80");
  fixture.b->Undo();
  fixture.Equal("base");
  fixture.b->Redo();
  fixture.Equal("base\xF0\x9F\x98\x80");
  fixture.c->Stop();
  fixture.c.reset();
  // A fresh replica of an existing identity receives a current native snapshot;
  // historical content must not subsequently be replayed twice.
  auto returning = fixture.Make("C", "Carol");
  returning->SetReplicaStore(fixture.directory / "C/fresh-replica");
  fixture.c = std::move(returning);
  fixture.c->Start();
  Until([&] { return fixture.c->View().ready; });
  CHECK(!fixture.c->View().in_room);
  fixture.Login(*fixture.c, "c@example.test");
  fixture.c->JoinRoom(fixture.Invite("c@example.test"));
  Until([&] { return fixture.c->View().in_room; });
  fixture.Equal("base\xF0\x9F\x98\x80");
  fixture.a->EditText(fixture.a->View().revision, "base\xF0\x9F\x98\x80!");
  fixture.Equal("base\xF0\x9F\x98\x80!");
  fixture.c->Stop(); fixture.b->Stop(); fixture.a->Stop();
  fixture.a->Start(); fixture.b->Start(); fixture.c->Start();
  Until([&] { return fixture.a->View().ready && fixture.b->View().ready &&
                     fixture.c->View().ready; });
  fixture.Equal("base\xF0\x9F\x98\x80!");
  std::cout << "PASS durable offline packet restore, undo history and returning snapshot\n";
}

void TestMailboxStoredThenDeliveredWithSenderAbsent() {
  Fixture fixture{true};
  fixture.a->EditText(fixture.a->View().revision, "base");
  fixture.Equal("base");
  Until([&] { return fixture.ServiceStats().pending == 0; });
  auto const before = fixture.a->View().mailbox_stored;
  fixture.hub.Block("B", true);
  fixture.a->EditText(fixture.a->View().revision, "base-mailbox");
  Checkpoint(*fixture.a);
  Until([&] { return fixture.a->View().mailbox_stored > before &&
                     fixture.ServiceStats().pending > 0; });
  CHECK(fixture.b->View().text == "base");
  auto const stored = fixture.ServiceStats().stored;
  auto const delivered = fixture.ServiceStats().delivered;
  // Both sender and service restart while recipient remains unavailable.
  fixture.a->Stop();
  fixture.RestartMailbox();
  CHECK(fixture.ServiceStats().stored >= stored);
  CHECK(fixture.ServiceStats().delivered >= delivered);
  CHECK(fixture.ServiceStats().pending > 0);
  fixture.hub.Block("B", false);
  Until([&] { return fixture.b->View().text == "base-mailbox"; });
  // Sender is still stopped. This can only arrive through the durable service.
  Until([&] { return fixture.ServiceStats().delivered > delivered; });
  CHECK(!fixture.a->View().ready);
  fixture.a->Start();
  Until([&] { return fixture.a->View().ready; });
  fixture.Equal("base-mailbox");
  Until([&] { return fixture.ServiceStats().pending == 0; });
  CHECK(fixture.a->View().mailbox_delivered > 0);
  fixture.a->Undo();
  fixture.Equal("base");
  fixture.a->Redo();
  fixture.Equal("base-mailbox");
  std::cout << "PASS mailbox stored/delivered distinction, service restart and absent-sender delivery\n";
}

void TestOwnedDocumentBeforeTransportReadyAndSingleWriter() {
  Fixture fixture;
  fixture.a->EditText(fixture.a->View().revision, "owned");
  fixture.Equal("owned");
  auto duplicate = fixture.Make("A", "Duplicate");
  duplicate->Start();
  Until([&] { return duplicate->View().status.find("already open") != std::string::npos; });
  CHECK(!duplicate->View().ready);
  std::promise<bool> rejected;
  auto result = rejected.get_future();
  duplicate->Checkpoint([&](bool ok) { rejected.set_value(ok); });
  CHECK(result.wait_for(5s) == std::future_status::ready && !result.get());
  duplicate->Stop();
  fixture.a->Stop();
  {
    std::lock_guard lock{fixture.hub.mutex}; fixture.hub.dormant.insert("A");
  }
  fixture.a->Start();
  Until([&] { return fixture.a->View().ready && fixture.a->View().in_room; });
  CHECK(fixture.a->View().signed_in && fixture.a->View().text == "owned");
  fixture.a->EditText(fixture.a->View().revision, "owned offline");
  Checkpoint(*fixture.a);
  CHECK(fixture.a->View().text == "owned offline");
  CHECK(fixture.b->View().text == "owned");
  {
    std::lock_guard lock{fixture.hub.mutex}; fixture.hub.dormant.erase("A");
  }
  fixture.Equal("owned offline");
  std::cout << "PASS owned local editing before transport readiness and rejected second writer\n";
}

void TestAccountGateAndRejectedInvite() {
  Fixture fixture;
  fixture.a->EditText(fixture.a->View().revision, "protected");
  fixture.Equal("protected");
  fixture.b->SignOut();
  Until([&] { return !fixture.b->View().signed_in; });
  fixture.b->EditText(fixture.b->View().revision, "unauthorized edit");
  Checkpoint(*fixture.b);
  CHECK(fixture.b->View().text == "protected");
  fixture.b->Authenticate(false, "b@example.test", "wrong-password");
  Until([&] { return fixture.b->View().account_status == "Invalid email or password"; });
  CHECK(!fixture.b->View().signed_in);
  fixture.Login(*fixture.b, "b@example.test");
  auto intruder = fixture.Make("D", "Intruder");
  intruder->Start(); Until([&] { return intruder->View().ready; });
  fixture.Login(*intruder, "intruder@example.test");
  intruder->JoinRoom(fixture.Invite("b@example.test"));
  Until([&] { return intruder->View().status.find("invitation was rejected") != std::string::npos; });
  CHECK(!intruder->View().in_room);
  CHECK(fixture.a->View().carets.size() == 3);
  intruder->Stop();
  std::cout << "PASS account-gated edits, wrong credentials and account-specific invitation rejection\n";
}

void TestInvitationRecoversAfterAuthorityTimeout() {
  Fixture fixture;
  auto returning = fixture.Make("D", "Delayed guest");
  returning->Start();
  Until([&] { return returning->View().ready; });
  fixture.Login(*returning, "returning@example.test");
  fixture.Invite("returning@example.test");
  fixture.a->CreateInvite("not-an-email");
  Until([&] {
    auto const view = fixture.a->View();
    return view.invite.empty() && view.account_status == "Enter the invitee's editor account email";
  });
  auto invitation = fixture.Invite("  returning@example.test  ");
  CHECK(fixture.a->View().account_status == "Invitation ready. Copy it for the invitee.");
  {
    std::lock_guard lock{fixture.authority.mutex};
    fixture.authority.interrupt_next_claim = true;
    fixture.authority.interrupt_next_admission = true;
  }
  returning->JoinRoom(std::move(invitation));
  Until([&] { return returning->View().status.find("Retrying the invitation") != std::string::npos; });
  Until([&] { return fixture.a->View().status.find("Retrying participant authorization") != std::string::npos; });
  Until([&] { return returning->View().in_room; });
  returning->Stop();
  std::cout << "PASS claim and admission resume after account transport timeouts\n";
}

void TestFailedRecipientCheckpointDoesNotConfirmDelivery() {
  Fixture fixture{true};
  fixture.a->EditText(fixture.a->View().revision, "durable base");
  fixture.Equal("durable base");
  Until([&] { return fixture.ServiceStats().pending == 0; });
  // An empty directory at the writer's exact temporary-file path forces the
  // actual native save to fail on every backend, without altering user.bin.
  auto const obstruction = EditorReplicaCheckpointDirectory(fixture.directory / "B/replica") / "user.bin.pending";
  CHECK(std::filesystem::create_directory(obstruction));
  fixture.a->EditText(fixture.a->View().revision, "durable base changed");
  Checkpoint(*fixture.a);
  Until([&] { return !fixture.b->View().ready &&
      fixture.b->View().status == "Shared document synchronization failed"; });
  Until([&] { return fixture.ServiceStats().pending > 0 &&
                     fixture.c->View().text == "durable base changed"; });
  std::promise<bool> rejected;
  auto completed = rejected.get_future();
  fixture.b->Checkpoint([&](bool ok) { rejected.set_value(ok); });
  CHECK(completed.wait_for(5s) == std::future_status::ready && !completed.get());
  fixture.b->Stop();
  CHECK(std::filesystem::remove(obstruction));  // Verified, owned empty directory.
  fixture.b->Start();
  fixture.Equal("durable base changed");
  Until([&] { return fixture.ServiceStats().pending == 0; });
  std::cout << "PASS actual failed recipient checkpoint withholds delivery and restart retries\n";
}

bool Transfer(EditorSession& session, std::filesystem::path directory, bool importing) {
  std::promise<bool> completed;
  auto result = completed.get_future();
  auto done = [&](bool ok, std::string error) {
    if (!ok && importing) std::cerr << "USER import rejected: " << error << '\n';
    completed.set_value(ok);
  };
  if (importing) session.ImportUser(std::move(directory), done);
  else session.ExportUser(std::move(directory), done);
  CHECK(result.wait_for(10s) == std::future_status::ready);
  return result.get();
}
void TestPortableUserMergeRetainsDestinationLocal() {
  Fixture fixture;
  fixture.a->EditText(fixture.a->View().revision, "base");
  fixture.Equal("base");
  fixture.hub.Hold(true);
  fixture.a->EditText(fixture.a->View().revision, "bXase");
  fixture.b->EditText(fixture.b->View().revision, "baYse");
  Checkpoint(*fixture.a); Checkpoint(*fixture.b);
  auto const destination = fixture.b->View();
  auto const portable = fixture.directory / "portable-A";
  CHECK(Transfer(*fixture.a, portable, false));
  EditorUserTransfer user;
  std::string error;
  CHECK(ReadEditorUser(portable, user, error));
  auto const replica_local = ae::ObjId{0x7e000001};
  CHECK(!user.document.layers.contains(replica_local));
  for (auto const& [id, layers] : user.document.layers) {
    CHECK(layers && !layers->contains(SharedNodeLocalState::kClassId) &&
          !layers->contains(SharedPeerState::kClassId));
  }
  {
    ae::RamDomainStorage exported;
    exported.state = user.document.layers;
    ae::Domain domain{exported};
    ae::DomainGraph graph{&domain, ae::GraphSerializationScope::NetworkShared};
    auto held = graph.LoadRoot(user.document.root_id);
    CHECK(held && held->GetClassId() == Document::kClassId);
    bool checked_edit = false;
    for (auto const& record : held.as<Document>()->journal) {
      auto event = record.event.Load();
      CHECK(event && event->origin_id().is_valid() &&
            !exported.state.contains(event->origin_id()));
      if (checked_edit || event->GetClassId() != ReplaceEvent::kClassId) continue;
      checked_edit = true;
      for (auto const invalid_origin : {ae::ObjId{}, ae::ObjId{0x7e009999}}) {
        event->SetOriginId(invalid_origin);
        SharedGraphSnapshot changed_event;
        CHECK(CaptureSharedGraph(*event, changed_event));
        auto rejected = user.document;
        rejected.layers.at(record.event.id()) = changed_event.layers.at(record.event.id());
        CHECK(!ResolveEditorUserEventOrigins(rejected));
      }
    }
    CHECK(checked_edit);
  }
  {
    ae::RamDomainStorage checkpoint;
    CHECK(LoadUserStorageFile(checkpoint,
        EditorReplicaCheckpointDirectory(fixture.directory / "B/replica")));
    CHECK(checkpoint.state.contains(replica_local));
    bool saw_delivery = false, saw_peer = false, saw_document = false;
    for (auto const& [id, layers] : checkpoint.state) {
      if (!layers) continue;
      auto const scope = checkpoint.ReadObjectScope(id);
      auto const local = scope && scope->root_id == replica_local;
      if (id == replica_local) CHECK(local);
      if (layers->contains(SharedNodeLocalState::kClassId)) {
        CHECK(local);
        saw_delivery = true;
      }
      if (layers->contains(SharedPeerState::kClassId)) {
        CHECK(local);
        saw_peer = true;
      }
      if (layers->contains(Document::kClassId)) {
        CHECK(!local && scope && scope->root_id.is_valid());
        saw_document = true;
      }
    }
    CHECK(saw_document && saw_delivery && saw_peer);
  }
  {
    ae::RamDomainStorage storage; storage.state = user.document.layers;
    ae::Domain domain{storage};
    ae::DomainGraph graph{&domain, ae::GraphSerializationScope::NetworkShared};
    auto held = graph.LoadRoot(user.document.root_id);
    CHECK(held && held->GetClassId() == Document::kClassId);
    CHECK(!held.as<Document>()->local_state.is_valid());
    for (auto const& descriptor : held.as<Document>()->links)
      CHECK(!descriptor->local_transport.is_valid());
  }
  CHECK(Transfer(*fixture.b, portable, true));
  CHECK(fixture.b->View().text == "bXaYse");
  CHECK(fixture.b->View().local_uid == destination.local_uid);
  CHECK(fixture.b->View().account_email == destination.account_email);
  CHECK(fixture.b->View().signed_in == destination.signed_in);
  CHECK(Transfer(*fixture.b, portable, true));  // Idempotent import.
  CHECK(fixture.b->View().text == "bXaYse");
  // A private replica directory is never overwritten by portable export.
  CHECK(!Transfer(*fixture.b, fixture.directory / "B/replica", false));
  fixture.hub.Hold(false);
  fixture.Equal("bXaYse");  // B's pre-import pending local Event still delivers.
  fixture.b->Stop(); fixture.b->Start();
  Until([&] { return fixture.b->View().ready; });
  CHECK(fixture.b->View().text == "bXaYse");
  CHECK(fixture.b->View().local_uid == "B" && fixture.b->View().account_email == "b@example.test");
  fixture.b->Undo(); fixture.Equal("bXase");
  fixture.b->Redo(); fixture.Equal("bXaYse");
  fixture.a->Stop();
  {
    std::lock_guard lock{fixture.hub.mutex}; fixture.hub.dormant.insert("A");
  }
  fixture.a->Start(); Until([&] { return fixture.a->View().ready; });
  CHECK(Transfer(*fixture.a, fixture.directory / "portable-offline", false));
  std::cout << "PASS portable native USER excludes SDK/account LOCAL and merges offline edits\n";
}

void TestTerminalAdapterFailureRecoversWithinRunningSession() {
  Fixture fixture;
  fixture.a->EditText(fixture.a->View().revision, "before failure");
  fixture.Equal("before failure");
  unsigned previous;
  {
    std::lock_guard lock{fixture.hub.mutex};
    previous = fixture.hub.connections["A"];
    fixture.hub.failed.insert("A");
  }
  Until([&] { return fixture.a->View().status == "Document ready locally; reconnecting"; });
  CHECK(fixture.a->View().ready && fixture.a->View().in_room);
  fixture.a->EditText(fixture.a->View().revision, "during failure");
  Checkpoint(*fixture.a);
  CHECK(fixture.a->View().text == "during failure");
  Until([&] {
    std::lock_guard lock{fixture.hub.mutex}; return fixture.hub.connections["A"] > previous;
  });
  {
    std::lock_guard lock{fixture.hub.mutex}; fixture.hub.failed.erase("A");
  }
  fixture.Equal("during failure");
  CHECK(fixture.a->View().local_uid == "A" && fixture.a->View().signed_in);
  {
    std::lock_guard lock{fixture.hub.mutex}; fixture.hub.failed.insert("D");
  }
  auto fresh = fixture.Make("D", "Fresh");
  fresh->Start();
  Until([&] { return fresh->View().status == "Connection retry scheduled"; });
  CHECK(!fresh->View().ready);
  {
    std::lock_guard lock{fixture.hub.mutex}; fixture.hub.failed.erase("D");
  }
  Until([&] { return fresh->View().ready; });
  fixture.Login(*fresh, "fresh@example.test");
  fresh->CreateRoom(); Until([&] { return fresh->View().in_room; });
  fresh->Stop();
  std::cout << "PASS terminal adapter failure recovers fresh/owned sessions without app restart\n";
}
void TestPushCallbackPersistsBeforeRegistration() {
  Fixture fixture;fixture.a->Stop();fixture.a->ConfigurePush("PUSH");
  {std::lock_guard lock{fixture.hub.mutex};fixture.hub.dormant.insert("A");}
  fixture.a->Start();fixture.a->UpdatePushToken("fcm","LOCAL_RUNTIME_ONLY_DEVICE_TOKEN");
  auto local_directory=fixture.directory/"A/local/push";
  Until([&]{return std::filesystem::exists(local_directory/"user.bin");});
  fixture.a->Stop();
  {
    EditorPushLocal local{local_directory,{}};CHECK(local.Open());
    CHECK(local.Pending()&&local.Address()=="LOCAL_RUNTIME_ONLY_DEVICE_TOKEN");
  }
  fixture.a->Start();Until([&]{return fixture.a->View().ready;});
  auto portable=fixture.directory/"portable-with-private-push";
  CHECK(Transfer(*fixture.a,portable,false));
  EditorUserTransfer transfer;std::string error;CHECK(ReadEditorUser(portable,transfer,error));
  CHECK(!transfer.document.layers.contains(ae::ObjId{0x7e000005}));
  fixture.a->RemovePushToken();fixture.a->Stop();
  {
    EditorPushLocal local{local_directory,{}};CHECK(local.Open());
    CHECK(local.Pending()&&local.Removing()&&local.Address().empty());
  }
  std::cout<<"PASS push callback stored before SDK readiness, LOCAL survives cold open and portable USER excludes it\n";
}
void TestDiagnosticRetriesWhileDocumentIdle() {
  Fixture fixture;fixture.hub.Hold(true);
  auto before=fixture.a->View();
  EditorDebugRecord record;record.id=NewEditorDebugId();record.source="model-event";
  record.scenario="isolated-idle-retry";record.locale="en";record.before={1,2};record.event_or_publication={3,4};
  std::promise<bool> delivered;auto receipt=delivered.get_future();
  fixture.a->SendDebugRecord(record,[&](bool ok){delivered.set_value(ok);});
  CHECK(receipt.wait_for(5s)==std::future_status::ready&&receipt.get());
  {
    std::lock_guard lock{fixture.authority.mutex};
    CHECK(fixture.authority.debug_attempts==2);
    CHECK(fixture.authority.debug_ids==std::vector<std::string>({record.id,record.id}));
  }
  CHECK(fixture.a->View().revision==before.revision);
  CHECK(fixture.a->View().text==before.text);
  std::cout<<"PASS diagnostic first-failure retry to immutable receipt while document/publication idle\n";
}
void TestNativeEnrollmentAndSeparateApplicationTelemetry() {
  Fixture fixture;
  fixture.a->SetTelemetryBuild({"windows","R0","shared-editor",std::string(40,'a'),{}});
  Checkpoint(*fixture.a);
  {std::lock_guard lock{fixture.authority.mutex};CHECK(fixture.authority.enrollment_attempts==0);}
  fixture.a->SetTelemetryBuild({"windows","R2","shared-editor",std::string(40,'a'),std::string(64,'b')});
  Until([&]{std::lock_guard lock{fixture.authority.mutex};return fixture.authority.enrollment_attempts==1;});
  {
    std::lock_guard lock{fixture.authority.mutex};
    CHECK(fixture.authority.enrolled_build==std::vector<std::string>({"A","windows","R2","shared-editor",std::string(40,'a'),std::string(64,'b')}));
  }
  std::string private_text="PRIVATE_DOCUMENT_CONTENT_NEVER_TELEMETRY_PAYLOAD";
  fixture.a->EditText(fixture.a->View().revision,private_text);fixture.Equal(private_text);
#ifndef APPTRAVERSE_TELEMETRY_DISABLED
  // Exercise the actual framework worker/publication boundary, independently
  // of the editor's transport worker. No synthetic telemetry is emitted here.
  ae::RamDomainStorage framework_storage;ae::Domain framework_domain{framework_storage};
  auto framework_document=CreateDocument(framework_domain);
  ApplicationModelRuntime framework_runtime{PublicationObjectSource::CanonicalGraph};
  framework_runtime.Post([&](ae::Domain& domain){
    auto edit=ReplaceEvent::ptr::Create(ae::CreateWith{domain});
    CHECK(framework_document->PrepareReplace(*edit,0,0,"framework activity","framework-test"));
    framework_document->Commit(edit);
  });
  framework_runtime.Run(framework_domain,*framework_document,[&](ApplicationPublicationKind kind){
    CHECK(!framework_runtime.TakePublishedCopy().empty());
    if(kind==ApplicationPublicationKind::Incremental)framework_runtime.RequestStop();
  });
  CHECK(EditorTeleSink::Instance().DrainAll());CHECK(AppTraverseTeleSink::Instance().DrainAll());
  auto application=EditorTeleSink::Instance().GetBackend()->Snapshot(EditorTeleSink::kName);
  auto framework=AppTraverseTeleSink::Instance().GetBackend()->Snapshot(AppTraverseTeleSink::kName);
  auto app_records=ae::tele::raw::Decode(application),framework_records=ae::tele::raw::Decode(framework);
  CHECK(app_records.status==ae::tele::raw::DecodeStatus::kOk&&!app_records.records.empty());
  CHECK(framework_records.status==ae::tele::raw::DecodeStatus::kOk&&!framework_records.records.empty());
  CHECK(std::search(application.begin(),application.end(),private_text.begin(),private_text.end())==application.end());
  CHECK(std::search(framework.begin(),framework.end(),private_text.begin(),private_text.end())==framework.end());
#endif
  std::cout<<"PASS exact authenticated native build enrollment and separate app/framework local events without document payload\n";
}
void TestTypedWebGoogleRuntimeCallback() {
  Fixture fixture;
  {
    auto no_helper = fixture.Make("U", "No browser helper");
    no_helper->Start();Until([&]{return no_helper->View().ready;});
    no_helper->LoginWithGoogle();
    Until([&]{return no_helper->View().account_status == "Google browser helper is not configured";});
    CHECK(!no_helper->View().signed_in && !no_helper->View().account_busy);
    no_helper->Stop();
  }
  auto session=fixture.Make("D","Google callback");
  std::mutex mutex;std::deque<std::pair<std::string,GoogleInteractiveCompletion>> pending;
  std::atomic<unsigned> cancelled{};
  GoogleBrowserOptions options;options.type="web";
  options.interactive=[&](std::string client,std::string nonce,GoogleInteractiveCompletion done){
    CHECK(client=="isolated-web.apps.googleusercontent.com");std::lock_guard lock{mutex};pending.emplace_back(std::move(nonce),std::move(done));
  };
  options.cancel_interactive=[&]{++cancelled;};
  session->ConfigureGoogle(std::move(options));session->Start();Until([&]{return session->View().ready;});
  auto offer=[&](bool link = false){session->LoginWithGoogle(link);Until([&]{std::lock_guard lock{mutex};return !pending.empty();});
    std::lock_guard lock{mutex};auto result=std::move(pending.front());pending.pop_front();return result;};
  auto rejected=offer();rejected.second({"isolated-proof:wrong-nonce",{}});
  Until([&]{return !session->View().account_busy&&session->View().account_status=="Google proof rejected";});
  CHECK(!session->View().signed_in);
  auto accepted=offer();auto proof="isolated-proof:"+accepted.first;accepted.second({proof,{}});
  Until([&]{return session->View().signed_in;});
  CHECK(session->View().account_email=="google@example.test"&&session->View().text.empty());
  std::string safe=session->View().account_status+session->View().account_email+session->View().status+session->View().text;
  CHECK(safe.find(proof)==std::string::npos&&safe.find("PRIVATE_GOOGLE_SESSION_")==std::string::npos);
  session->Authenticate(false, "existing@example.test", "isolated-test-password");
  Until([&]{return session->View().account_email=="existing@example.test";});
  auto link = offer(true);link.second({"isolated-proof:"+link.first,{}});
  Until([&]{return session->View().account_status=="Google account linked";});
  CHECK(session->View().signed_in&&session->View().account_email=="existing@example.test");
  auto late=offer();unsigned finishes;
  {std::lock_guard lock{fixture.authority.mutex};finishes=fixture.authority.google_finishes;CHECK(finishes==3);CHECK(fixture.authority.google_types==std::vector<std::string>(8,"web"));}
  session->Stop();auto stopped=session->View();late.second({"isolated-proof:"+late.first,{}});CHECK(session->View()==stopped);
  session.reset();late.second({"isolated-proof:"+late.first,{}});
  {std::lock_guard lock{fixture.authority.mutex};CHECK(fixture.authority.google_finishes==finishes);}
  CHECK(cancelled>0);
  std::cout<<"PASS typed Web Google native authority flow, nonce/proof rejection and private late-callback gate\n";
}

void WriteLegacyProfile(std::filesystem::path const& executable,
                         std::filesystem::path const& store) {
#ifdef _WIN32
  auto command = L"\"" + executable.wstring() + L"\" \"" + store.wstring() + L"\"";
  STARTUPINFOW startup{}; startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  CHECK(CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process));
  CHECK(WaitForSingleObject(process.hProcess, 30000) == WAIT_OBJECT_0);
  DWORD code{}; CHECK(GetExitCodeProcess(process.hProcess, &code));
  CloseHandle(process.hThread); CloseHandle(process.hProcess);
  CHECK(code == 0);
#else
  auto const child = fork(); CHECK(child >= 0);
  if (child == 0) {
    auto const program = executable.string(), destination = store.string();
    execl(program.c_str(), program.c_str(), destination.c_str(), static_cast<char*>(nullptr));
    _exit(127);
  }
  int status{}; CHECK(waitpid(child, &status, 0) == child);
  CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
#endif
}
void TestRejectsEarlierReplica(std::filesystem::path const& writer) {
  auto const base = std::filesystem::absolute(std::filesystem::temp_directory_path());
  auto const profile = base / ("apptraverse-editor-session-reject-earlier-" + std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  CHECK(profile.is_absolute() && std::filesystem::equivalent(profile.parent_path(), base));
  CHECK(!std::filesystem::exists(profile));
  auto const replica = profile / "replica";
  WriteLegacyProfile(writer, replica);
  auto const file = replica / "user.bin";
  auto read = [&] {
    std::ifstream input(file, std::ios::binary);
    CHECK(input.good());
    return std::string{std::istreambuf_iterator<char>{input}, {}};
  };
  auto const original = read();
  CHECK(!original.empty());
  {
    EditorSession session{profile, "Earlier editor", {}, {}, {},
        [](auto const&) -> ConnectionAdapters {
          CHECK(false && "Unsupported replica attempted to construct a transport");
          return {};
        }};
    session.Start();
    Until([&] { return session.View().status == "Unsupported editor replica format"; });
    CHECK(!session.View().ready);
    session.Stop();
  }
  CHECK(read() == original);
  CHECK(!std::filesystem::exists(EditorReplicaCheckpointDirectory(replica) / "user.bin"));
  CHECK(profile.is_absolute() && std::filesystem::equivalent(profile.parent_path(), base));
  CHECK(profile.filename().string().starts_with("apptraverse-editor-session-reject-earlier-"));
  std::filesystem::remove_all(profile);
  std::cout << "PASS earlier native replica rejected, source preserved and no new checkpoint\n";
}
void TestOfflineAuditStartsWithoutTransport(bool native_batch = false) {
  auto const profile = std::filesystem::temp_directory_path() /
      ("apptraverse-editor-offline-audit-" + NewEditorDebugId());
  std::string const input = native_batch ? "A01SaveCurrent" : "offline document";
  std::string const expected = native_batch ? input + "X" : input;
  auto make_session = [&] {
    auto session = std::make_unique<EditorSession>(profile, "Offline audit",
        [] {}, EditorSession::PrepareProfile{}, EditorSession::FlushProfile{},
        [](auto const&) -> ConnectionAdapters {
          CHECK(false && "Offline audit attempted to construct a transport");
          return {};
        });
    session->EnableOfflineAudit();
    if (native_batch) session->EnableNativeInputBatching();
    session->Start();
    Until([&] { return session->View().ready && session->View().in_room; });
    CHECK(!session->View().signed_in && !session->View().can_invite);
    return session;
  };
  {
    auto session = make_session();
    if (native_batch) {
      std::promise<void> parked, release;
      auto gate = release.get_future();
      session->InspectReplica([&](Document const* document, std::size_t) {
        CHECK(document);
        parked.set_value();
        gate.wait();
      });
      CHECK(parked.get_future().wait_for(std::chrono::seconds{15}) ==
            std::future_status::ready);
      auto const revision = session->View().revision;
      for (std::size_t size = 1; size <= input.size(); ++size) {
        session->EditText(revision, input.substr(0, size), size, true);
        session->MoveCaret(revision, size, size);
      }
      std::promise<EditorView> first_checkpoint, last_checkpoint;
      session->Checkpoint([&](bool saved) {
        CHECK(saved);
        first_checkpoint.set_value(session->View());
      });
      session->EditText(revision, expected, expected.size(), true);
      session->Checkpoint([&](bool saved) {
        CHECK(saved);
        last_checkpoint.set_value(session->View());
      });
      release.set_value();
      auto first = first_checkpoint.get_future();
      auto last = last_checkpoint.get_future();
      CHECK(first.wait_for(std::chrono::seconds{15}) == std::future_status::ready);
      CHECK(last.wait_for(std::chrono::seconds{15}) == std::future_status::ready);
      auto const before = first.get();
      auto const after = last.get();
      CHECK(before.text == input && before.edit_sequence == input.size() && before.can_undo);
      CHECK(after.text == expected && after.edit_sequence == expected.size() && after.can_undo);
    } else {
      session->EditText(session->View().revision, input);
      Until([&] { return session->View().text == input; });
      Checkpoint(*session);
    }
  }
  {
    auto session = make_session();
    CHECK(session->View().text == expected && session->View().can_undo);
    if (native_batch) {
      session->Undo();
      Until([&] { return session->View().text == input; });
    }
    session->Undo();
    Until([&] { return session->View().text.empty(); });
    session->Redo();
    Until([&] { return session->View().text == input; });
    if (native_batch) {
      session->Redo();
      Until([&] { return session->View().text == expected; });
    }
  }
  std::filesystem::remove_all(profile);
  if (native_batch) std::cout << "PASS native input batch, ordered checkpoint, cold restore and undo/redo\n";
  else std::cout << "PASS offline audit without a transport, local edit, cold restore and undo/redo\n";
}
}  // namespace

int main(int argc, char** argv) {
  EnableNoninteractiveCrt();
  if(argc>=3&&std::string{argv[1]}=="--case") {
    auto const name=std::string{argv[2]};
    if(name=="concurrent") {int const count=argc==4?std::atoi(argv[3]):1;CHECK(count>0&&count<=1000);for(int i=0;i<count;++i)TestStaleNativeObservationAndSelectiveUndo();}
    else if(name=="offline-audit")TestOfflineAuditStartsWithoutTransport();
    else if(name=="native-input-batch")TestOfflineAuditStartsWithoutTransport(true);
    else if(name=="portable-user")TestPortableUserMergeRetainsDestinationLocal();
    else if(name=="earlier-replica") {CHECK(argc==4);TestRejectsEarlierReplica(std::filesystem::u8path(argv[3]));}
    else if(name=="google")TestTypedWebGoogleRuntimeCallback();
    else if(name=="telemetry")TestNativeEnrollmentAndSeparateApplicationTelemetry();
    else CHECK(false);
    return 0;
  }
  TestOfflineAuditStartsWithoutTransport();
  TestOfflineAuditStartsWithoutTransport(true);
  TestThreeParticipantsRapidEditsAndCarets();
  TestStaleNativeObservationAndSelectiveUndo();
  TestDurableOfflineRestoreAndJoinSnapshot();
  TestMailboxStoredThenDeliveredWithSenderAbsent();
  TestOwnedDocumentBeforeTransportReadyAndSingleWriter();
  TestAccountGateAndRejectedInvite();
  TestInvitationRecoversAfterAuthorityTimeout();
  TestFailedRecipientCheckpointDoesNotConfirmDelivery();
  TestPortableUserMergeRetainsDestinationLocal();
  TestTerminalAdapterFailureRecoversWithinRunningSession();
  TestPushCallbackPersistsBeforeRegistration();
  TestDiagnosticRetriesWhileDocumentIdle();
  TestNativeEnrollmentAndSeparateApplicationTelemetry();
  TestTypedWebGoogleRuntimeCallback();
  if (argc == 2) TestRejectsEarlierReplica(std::filesystem::u8path(argv[1]));
  std::cout << "PASS shared editor worker/transport session regression suite\n";
}
