#ifndef APPTRAVERSE_CHAT_SESSION_H_
#define APPTRAVERSE_CHAT_SESSION_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "apptraverse/connection_runtime.h"

namespace apptraverse::chat {

enum class Presence { Unknown, Online, Offline };

// Stable presentation key. Headless consumers retain the English diagnostic.
enum class ChatStatus {
  Unspecified,
  Starting,
  Connected,
  WaitingForHost,
  Restored,
  EnterHost,
  RoomCommitFailed,
  RoomCreated,
  InvalidHostId,
  FindingRoom,
  HostCommitFailed,
  MessageTooLong,
  NotMember,
  MessageCommitFailed,
  SnapshotFailed,
  AdmissionFailed,
  OpenProfileFailed,
  NameTooLong,
  CreateProfileFailed,
  Connecting,
  ConnectionFailed,
  IdentitySaveFailed,
  InitializationFailed,
  DeliveryCommitFailed,
  StateCommitFailed,
  Stopped,
  CheckpointFailed,
  Count
};

inline constexpr char const* ChatStatusText(ChatStatus status) {
  constexpr char const* messages[] = {
      "",
      "Starting connection...",
      "Connected",
      "Waiting for the host...",
      "Session restored",
      "Enter the host ID",
      "Could not commit the room in memory",
      "Room created. Share your ID",
      "Invalid host ID",
      "Finding the host room...",
      "Could not commit the host selection",
      "Message is too long (8192 bytes maximum)",
      "This client is not a room participant",
      "Could not commit the message",
      "Could not commit the returning participant snapshot",
      "Could not commit the participant admission",
      "Could not open the chat profile",
      "Name is too long (256 bytes maximum)",
      "Could not create the chat profile",
      "Connecting...",
      "Transport connection failed",
      "Could not store SDK identity",
      "Could not initialize the chat",
      "Could not commit delivery progress",
      "SharedNode could not commit its state",
      "Stopped",
      "Could not commit chat checkpoint",
  };
  static_assert(sizeof(messages) / sizeof(*messages) ==
                static_cast<std::size_t>(ChatStatus::Count));
  return messages[static_cast<std::size_t>(status)];
}

struct ParticipantView {
  std::string name;
  std::string uid;
  Presence presence{Presence::Unknown};
  ConnectionRoute route{ConnectionRoute::Unknown};
  bool initial_state_confirmed{};
  bool operator==(ParticipantView const&) const = default;
};

// Value-only publication. The UI owns its copy; no model/SDK pointers cross
// the model thread boundary.
struct ChatMessageView {
  std::string id, author_uid, author_name, text;
  // Original SharedNode event order timestamp, Unix microseconds UTC.
  std::uint64_t sent_at_utc_us{0};
  // True only after every remote member has durably acknowledged the event.
  bool delivered{false};
  // Sender-local elapsed time from commit to all-recipient ACK; absent on replay.
  std::optional<std::uint64_t> ack_elapsed_us;
  // Shared-text client timestamp when a live Append first becomes visible.
  std::optional<std::int64_t> received_at_utc_us{};
  bool operator==(ChatMessageView const&) const = default;
};

struct ChatView {
  SessionObservation connection;
  std::string local_uid;
  std::string invite;
  std::string document_text;
  std::string status;
  std::vector<ParticipantView> participants;
  std::vector<std::string> messages;
  std::vector<ChatMessageView> message_records;
  bool push_registered{false};
  int push_notify_status{-1};
  std::uint64_t push_notify_request{};
  bool ready{false};
  bool failed{false};
  bool in_room{false};
  bool locally_online{false};
  bool tcp_path_verified{false};
  bool udp_path_verified{false};
  std::size_t retained_events{0};
  std::size_t pending_packets{0};
  // Progress reports are refreshed periodically even after all data is ACKed.
  std::size_t pending_progress_packets{0};
  ChatStatus status_code{ChatStatus::Unspecified};
  bool operator==(ChatView const&) const = default;
};

class ChatSession {
 public:
  // Called after a changed value publication, outside its lock, on the model
  // thread. The consumer schedules UI work; it must outlive Stop().
  using Changed = std::function<void()>;
  // Runtime platform setup runs on the model worker before opening its profile.
  // Browser OPFS must be mounted there, without blocking the browser UI thread.
  using PrepareProfile = std::function<bool()>;
  // Compatibility hook for platform SDK storage only; chat commits never call it.
  using FlushProfile = std::function<bool()>;
  using AdaptersFactory = std::function<ConnectionAdapters(std::filesystem::path const&)>;
  // The caller selects both adapters. The factory runs on the session worker.
  ChatSession(std::filesystem::path profile, std::string name, Changed changed,
              PrepareProfile prepare_profile, FlushProfile flush_profile,
              AdaptersFactory adapters);
  ~ChatSession();
  ChatSession(ChatSession const&) = delete;
  ChatSession& operator=(ChatSession const&) = delete;

  // Configure before Start; token updates may arrive from the Android SDK thread.
  void ConfigurePush(std::string service_uid);
  void RegisterPushToken(std::string token, bool apple = false);
  void RegisterWebPush(std::string endpoint);
  void NotifyPushPeers();
  void Start();
  void Stop();
  // Before Start: select a dedicated replica profile. One private native
  // checkpoint commits portable room state and installation-local delivery.
  // Checkpoint-enabled chat defaults to a replica directory in its profile.
  void SetReplicaStore(std::filesystem::path directory);
  // Before Start: use a native checkpoint supplied by the host and stage
  // subsequent snapshots in memory. Empty bytes bootstrap a fresh replica.
  // The adapter factory receives an empty SDK path in this mode.
  void SetReplicaState(std::vector<std::uint8_t> snapshot);
  // Before Start. nullopt disables disk checkpoints, zero writes an accepted
  // event immediately, a positive duration batches incoming events.
  bool SetCheckpointInterval(std::optional<std::chrono::microseconds> interval);
  // Native demo settings. Reads the optional millisecond override and uses
  // the demo's batch interval when it is absent.
  bool ConfigureCheckpointsFromEnvironment();
  bool CheckpointWritesEnabled() const;
  // Before Start: select the managed chat topology, where the authenticated
  // room host relays text events between clients that may never overlap. This
  // setting is independent of whether checkpoints are local or host-managed.
  void EnableManagedRoomRelay();
  // Before Start on the founding silent node. The trusted second UID becomes
  // part of the room graph and joins as a separate SharedSync peer.
  void SetManagedRoomReplica(std::string uid);
  // OS connectivity observation, queued onto the SDK/model worker.
  void NetworkChanged(NetworkObservation observation);
  enum class CheckpointMode { Save, InspectSaved };
  // Ordered model-worker callback. InspectSaved lets a host collect the
  // previously committed snapshot and outgoing packets in the same turn.
  void Checkpoint(std::function<void(bool)> completion,
                  CheckpointMode mode = CheckpointMode::Save);
  // For host-managed state, return the staged native snapshot on the model
  // worker. The host commits it before releasing accompanying packets.
  void CheckpointState(std::function<void(std::optional<std::vector<std::uint8_t>>)> completion,
                       CheckpointMode mode = CheckpointMode::Save);
  // Select before Start and use a dedicated replica profile.
  void EnableSharedText();
  void CreateRoom();
  void AppendText(std::string line, std::function<void(bool)> committed);
  void RemoveParticipant(std::string uid, std::function<void(bool)> committed);
  void LeaveRoom(std::function<void(bool)> completed);
  // Resolve the selected host's current room over the selected transport, then join it.
  // Only the host UID is user-visible; room object IDs stay in the protocol.
  void JoinRoom(std::string host_uid);
  void Send(std::string text);
  // Completion runs on the model worker after the local model commit.
  // Rejection after shutdown may complete synchronously on the caller.
  // Every submitted completion is invoked once, including startup failure.
  // A UI may clear its unchanged draft only when committed is true.
  void Send(std::string text, std::function<void(bool)> committed);
  ChatView View() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace apptraverse::chat
#endif
