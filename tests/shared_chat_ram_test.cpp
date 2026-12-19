#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <map>
#include <mutex>
#include <thread>
#include "apptraverse/chat_session.h"
#include "chat_memory_transport.h"
using namespace apptraverse;
using namespace std::chrono_literals;
using apptraverse::chat::test::Hub;
using apptraverse::chat::test::Presence;
using apptraverse::chat::test::Transport;
#define CHECK(x)                                            \
  do {                                                      \
    if (!(x)) {                                             \
      std::cerr << "FAIL " #x " line " << __LINE__ << '\n'; \
      std::abort();                                         \
    }                                                       \
  } while (false)
namespace {
template <class F>
void Until(F ready) {
  auto limit = std::chrono::steady_clock::now() + 5s;
  while (!ready()) {
    CHECK(std::chrono::steady_clock::now() < limit);
    std::this_thread::sleep_for(2ms);
  }
}
}  // namespace
int main() {
  auto path =
      std::filesystem::temp_directory_path() /
      ("apptraverse-chat-ram-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  std::filesystem::create_directories(path);
  // An old experimental business file is neither read nor rewritten.
  {
    std::ofstream file{path / "user.bin"};
    file << "old-business-sentinel";
  }
  std::atomic<unsigned> sdk_flushes{};
  chat::ChatSession session{path,
                            "RAM tester",
                            {},
                            {},
                            [&] {
                              ++sdk_flushes;
                              return true;
                            },
                            [](auto const&) {
                              return ConnectionAdapters{
                                  std::make_unique<Transport>(),
                                  std::make_unique<Presence>()};
                            }};
  session.Start();
  Until([&] { return session.View().ready; });
  CHECK(!session.View().in_room);
  session.CreateRoom();
  Until([&] { return session.View().in_room; });
  std::promise<bool> sent;
  auto accepted = sent.get_future();
  session.Send("private RAM message", [&](bool ok) { sent.set_value(ok); });
  CHECK(accepted.wait_for(5s) == std::future_status::ready && accepted.get());
  Until([&] { return session.View().messages.size() == 1; });
  std::promise<bool> checkpoint;
  auto completed = checkpoint.get_future();
  session.Checkpoint([&](bool ok) { checkpoint.set_value(ok); });
  CHECK(completed.wait_for(5s) == std::future_status::ready && completed.get());
  CHECK(sdk_flushes == 1);
  session.Stop();
  session.Start();
  Until([&] { return session.View().ready && !session.View().in_room; });
  CHECK(session.View().messages.empty() &&
        session.View().message_records.empty() &&
        session.View().pending_packets == 0);
  session.Stop();
  CHECK(sdk_flushes == 2);
  std::ifstream file{path / "user.bin"};
  std::string sentinel;
  std::getline(file, sentinel);
  CHECK(sentinel == "old-business-sentinel");
  file.close();
  for (auto const& entry : std::filesystem::directory_iterator(path))
    CHECK(entry.path().filename() == "user.bin");
  std::filesystem::remove_all(path);
  {
    Hub hub;
    std::string host_id = "a1111111-1111-4111-8111-111111111111",
                peer_id = "b2222222-2222-4222-8222-222222222222";
    auto factory = [&](std::string id) {
      return [&, id](auto const&) {
        return ConnectionAdapters{std::make_unique<Transport>(&hub, id),
                                  std::make_unique<Presence>()};
      };
    };
    chat::ChatSession host{path / "host", "Host", {}, {}, {}, factory(host_id)};
    chat::ChatSession peer{path / "peer", "Peer", {}, {}, {}, factory(peer_id)};
    host.Start();
    peer.Start();
    Until([&] { return host.View().ready && peer.View().ready; });
    host.CreateRoom();
    Until([&] { return host.View().in_room; });
    peer.JoinRoom(host_id);
    Until([&] {
      return peer.View().in_room && host.View().participants.size() == 2;
    });
    std::promise<bool> local_publication;
    auto local_visible = local_publication.get_future();
    peer.Send("before restart", [&](bool accepted) {
      auto const local = peer.View();
      local_publication.set_value(accepted && local.messages.size() == 1 &&
          local.messages.back() == "Peer: before restart" &&
          local.message_records.size() == 1 && !local.message_records.back().delivered);
    });
    CHECK(local_visible.wait_for(5s) == std::future_status::ready && local_visible.get());
    Until([&] {
      return host.View().messages.size() == 1 &&
             peer.View().messages.size() == 1;
    });
    auto first = peer.View().message_records.front().id;
    peer.Stop();
    // An outstanding write can occupy the SDK slot until Service finishes
    // dispatching inbound traffic for the returning participant.
    hub.busy_during_receive = true;
    peer.Start();
    Until([&] { return peer.View().ready && !peer.View().in_room; });
    CHECK(peer.View().messages.empty());
    peer.JoinRoom(host_id);
    Until([&] {
      return peer.View().in_room && peer.View().messages.size() == 1;
    });
    CHECK(peer.View().participants.size() == 2 &&
          host.View().participants.size() == 2);
    peer.Send("after restart");
    Until([&] {
      return host.View().messages.size() == 2 &&
             peer.View().messages.size() == 2;
    });
    CHECK(peer.View().message_records.back().id != first);
    host.Send("after rejoin host reply");
    Until([&] { return peer.View().messages.size() == 3; });
    CHECK(peer.View().messages.back() == "Host: after rejoin host reply");
    peer.Stop();

    // The opt-in replica store retains the plain chat application's journal.
    // Reopen it to replay the expected-room and attachment events from disk.
    auto const replay_profile = path / "peer-replay";
    peer.SetReplicaStore(replay_profile);
    peer.Start();
    Until([&] { return peer.View().ready && !peer.View().in_room; });
    peer.JoinRoom(host_id);
    Until([&] { return peer.View().in_room && peer.View().messages.size() == 3; });
    peer.Stop();
    CHECK(std::filesystem::exists(replay_profile / "user.bin"));
    peer.Start();
    Until([&] {
      return peer.View().ready && peer.View().in_room && peer.View().messages.size() == 3;
    });
    CHECK(peer.View().message_records.front().id == first);
    peer.Stop();
    host.Stop();
    CHECK(!std::filesystem::exists(path / "host/user.bin") &&
          !std::filesystem::exists(path / "peer/user.bin"));
  }
  {
    Hub hub;
    std::string const host_uid = "a1111111-1111-4111-8111-111111111111";
    std::string const first_uid = "b2222222-2222-4222-8222-222222222222";
    std::string const second_uid = "c3333333-3333-4333-8333-333333333333";
    auto factory = [&](std::string uid) {
      return [&, uid](auto const&) {
        return ConnectionAdapters{std::make_unique<Transport>(&hub, uid),
                                  std::make_unique<Presence>(&hub)};
      };
    };
    chat::ChatSession host{path / "host", "Editor", {}, {}, {}, factory(host_uid)};
    chat::ChatSession first{path / "first", "First", {}, {}, {}, factory(first_uid)};
    chat::ChatSession second{path / "second", "Second", {}, {}, {}, factory(second_uid)};
    for (auto* session : {&host, &first, &second}) {
      session->EnableSharedText();
      session->SetReplicaStore(path / (session == &host ? "host.bin" :
                                      session == &first ? "first.bin" : "second.bin"));
      session->Start();
      Until([&] { return session->View().ready; });
    }
    auto commit = [](auto submit) {
      std::promise<bool> result;
      auto future = result.get_future();
      submit([&](bool ok) { result.set_value(ok); });
      CHECK(future.wait_for(5s) == std::future_status::ready && future.get());
    };
    host.CreateRoom();
    Until([&] { return host.View().in_room; });
    first.JoinRoom(host_uid);
    Until([&] {
      return first.View().in_room &&
             std::ranges::any_of(host.View().participants, [&](auto const& peer) {
               return peer.uid == first_uid && peer.initial_state_confirmed;
             });
    });
    commit([&](auto done) { host.AppendText("  first  ", std::move(done)); });
    Until([&] { return first.View().document_text == "  first  \n"; });
    auto const receipt = first.View().message_records.back();
    CHECK(receipt.sent_at_utc_us > 0 && receipt.received_at_utc_us &&
          *receipt.received_at_utc_us >= static_cast<std::int64_t>(receipt.sent_at_utc_us));

    second.JoinRoom(host_uid);
    Until([&] {
      return second.View().document_text == "  first  \n" &&
             first.View().participants.size() == 3;
    });
    CHECK(!second.View().message_records.back().received_at_utc_us);
    commit([&](auto done) { host.AppendText("", std::move(done)); });
    Until([&] {
      return first.View().document_text == "  first  \n\n" &&
             second.View().document_text == "  first  \n\n";
    });
    auto first_presence = [&] {
      for (auto const& peer : host.View().participants) {
        if (peer.uid == first_uid && peer.name == "First") return peer.presence;
      }
      return chat::Presence::Unknown;
    };
    Until([&] { return first_presence() == chat::Presence::Online; });
    first.Stop();
    Until([&] { return first_presence() == chat::Presence::Offline; });
    CHECK(host.View().participants.size() == 3);
    commit([&](auto done) { host.AppendText("queued during outage", std::move(done)); });
    Until([&] {
      return host.View().pending_packets > 0 &&
             second.View().document_text == "  first  \n\nqueued during outage\n";
    });
    commit([&](auto done) { host.RemoveParticipant(first_uid, std::move(done)); });
    Until([&] {
      return host.View().participants.size() == 2 && second.View().participants.size() == 2;
    });
    first.Start();
    Until([&] { return first.View().ready && first.View().in_room; });
    commit([&](auto done) { host.AppendText("second only", std::move(done)); });
    Until([&] {
      return host.View().pending_packets == 0 &&
             second.View().document_text == "  first  \n\nqueued during outage\nsecond only\n";
    });
    CHECK(first.View().document_text == "  first  \n\n");

    commit([&](auto done) { second.LeaveRoom(std::move(done)); });
    Until([&] { return !second.View().in_room && host.View().participants.size() == 1; });
    first.Stop();
    second.Stop();
    second.Start();
    Until([&] { return second.View().ready && !second.View().in_room; });
    second.JoinRoom(host_uid);
    Until([&] {
      return second.View().document_text == "  first  \n\nqueued during outage\nsecond only\n" &&
             host.View().participants.size() == 2;
    });
    commit([&](auto done) { second.LeaveRoom(std::move(done)); });
    Until([&] { return !second.View().in_room && host.View().participants.size() == 1; });
    second.Stop();
    host.Stop();
    host.Start();
    Until([&] { return host.View().ready && host.View().in_room; });
    CHECK(host.View().document_text == "  first  \n\nqueued during outage\nsecond only\n");
    CHECK(host.View().participants.size() == 1);
    host.Stop();
    std::cout << "PASS shared text append, timestamp, snapshot, removal, leave and restart\n";
  }
  std::filesystem::remove_all(path);
  std::cout << "PASS chat RAM commit/checkpoint, same-identity "
               "restart/rejoin/send and ignored business disk file\n";
}
