#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "aether-miscpp/reflect/reflect.h"
#include "apptraverse/connection_runtime.h"
#include "editor_accounts.h"
#include "editor_google_login.h"
#include "editor_telemetry.h"
#include "editor_debug.h"

namespace apptraverse::example::shared_editor {
class Document;
struct EditorCaretView {
  std::string uid, name;
  std::uint64_t start{}, end{}; // Unicode scalar offsets in this publication.
  AE_REFLECT_MEMBERS(uid, name, start, end)
  bool operator==(EditorCaretView const&) const = default;
};
struct EditorView {
  std::string local_uid, text, status, account_email, account_status, invite;
  std::vector<EditorCaretView> carets;
  std::uint64_t revision{}, edit_sequence{};
  std::uint64_t mailbox_stored{}, mailbox_delivered{};
  bool ready{}, in_room{}, can_undo{}, can_redo{}, signed_in{}, account_busy{};
  // Runtime ownership projection. EditorUi carries it in the View event
  // flags without changing the persisted EditorView format.
  bool can_invite{};
  AE_REFLECT_MEMBERS(local_uid, text, status, account_email, account_status,
                     carets, revision, edit_sequence,
                     mailbox_stored, mailbox_delivered, ready, in_room,
                     can_undo, can_redo, signed_in, account_busy)
  bool operator==(EditorView const&) const = default;
};
// All commands enqueue model-worker work. UI consumers receive value-only
// publications; no native control or UI mirror owns a Document pointer.
class EditorSession {
 public:
  using Changed = std::function<void()>;
  using PrepareProfile = std::function<bool()>;
  using FlushProfile = std::function<bool()>;
  using AdaptersFactory = std::function<ConnectionAdapters(std::filesystem::path const&)>;
  EditorSession(std::filesystem::path profile, std::string name, Changed changed,
                PrepareProfile prepare, FlushProfile flush, AdaptersFactory adapters);
  ~EditorSession();
  EditorSession(EditorSession const&) = delete;
  void EnableOfflineAudit();
  void EnableNativeInputBatching();
  void Start();
  void ConfigureMailbox(std::string service_uid);
  void ConfigurePush(std::string service_uid);
  void SetTelemetryBuild(EditorTelemetryBuild build);
  void UpdatePushToken(std::string provider, std::string address);
  void RemovePushToken();
  void SendDebugRecord(EditorDebugRecord record, std::function<void(bool)> completion);
  void ConfigureAccounts(std::string service_uid);
  void SetAccountsFactory(EditorAccountsFactory factory);
  void ConfigureGoogle(GoogleBrowserOptions options);
  void LoginWithGoogle(bool link_account = false);
  void Authenticate(bool register_account, std::string email, std::string password);
  void SignOut();
  void CreateInvite(std::string allowed_email);
  using TransferCompletion = std::function<void(bool, std::string)>;
  void ExportUser(std::filesystem::path directory, TransferCompletion completion);
  void ImportUser(std::filesystem::path directory, TransferCompletion completion);
  void Stop();
  void SetReplicaStore(std::filesystem::path directory);
  using FaultRecorder = std::function<bool(EditorDebugRecord const&)>;
  void SetFaultRecorder(FaultRecorder recorder);
  void CrashModel();
  void Checkpoint(std::function<void(bool)> completion);
  // Explicit worker-affine inspection capability. The borrowed document is
  // read-only and valid only during completion; no SessionRoot/credentials are
  // exposed, serialized, published or transmitted by this method.
  void InspectReplica(std::function<void(Document const*, std::size_t)> completion);
  void CreateRoom();
  void JoinRoom(std::string host_uid);
  // revision identifies the exact observed text/AtomIds. Resolve the native
  // text diff against that observation before committing stable-ID Events.
  void EditText(std::uint64_t revision, std::string text, std::uint64_t sequence = 0,
                bool native_append = false);
  void MoveCaret(std::uint64_t revision, std::uint64_t start, std::uint64_t end);
  void Undo();
  void Redo();
  EditorView View() const;
 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
} // namespace apptraverse::example::shared_editor
