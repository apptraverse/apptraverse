#pragma once

#include "chat_memory_transport.h"

namespace apptraverse::chat::test {

// The fixture APK uses two real ChatSession instances over the test memory
// transport. The peer only replies after it receives a message from the UI.
class AndroidLocalChatFixture {
 public:
  AndroidLocalChatFixture(std::filesystem::path profile, bool chat_hosts,
                          ChatSession::Changed changed)
      : chat_hosts_{chat_hosts},
        peer_{std::move(profile), "Local fixture peer", std::move(changed), {},
              {}, Adapters(hub_, kPeerUid)} {
    peer_.Start();
  }

  ChatSession::AdaptersFactory UiAdapters() {
    return Adapters(hub_, kChatUid);
  }

  void Pump(ChatView const& chat) {
    auto const peer = peer_.View();
    if (!room_requested_ && peer.ready && (!chat_hosts_ || chat.in_room)) {
      room_requested_ = true;
      if (chat_hosts_)
        peer_.JoinRoom(kChatUid);
      else
        peer_.CreateRoom();
    }
    if (!replied_ && peer.in_room && !peer.messages.empty()) {
      replied_ = true;
      peer_.Send("peer-reply Привет 🌍");
    }
  }

 private:
  static constexpr char kChatUid[] = "00000000-0000-4000-8000-000000000001";
  static constexpr char kPeerUid[] = "00000000-0000-4000-8000-000000000002";
  bool chat_hosts_;
  bool room_requested_{};
  bool replied_{};
  Hub hub_;
  ChatSession peer_;
};

}  // namespace apptraverse::chat::test
