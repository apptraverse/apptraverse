#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "aether-objects/obj/obj_id.h"
#include "apptraverse/byte_link.h"

namespace apptraverse::example::shared_editor {
inline constexpr char kEditorMailboxAppId[] = "apptraverse.shared-editor.v1";

struct MailboxStats {
  std::uint64_t stored{}, delivered{}, pending{};
  bool operator==(MailboxStats const&) const = default;
};

// Native addressed queue service. It acknowledges Put only after its Node graph
// is saved. Delivered requires the addressed recipient's persisted-apply receipt.
// The transport's authenticated source identity controls host/member authority.
class EditorMailboxService {
 public:
  EditorMailboxService(IByteLink& transport, std::filesystem::path store,
                       std::string app_id = kEditorMailboxAppId);
  ~EditorMailboxService();
  void Service(std::uint64_t now_us);
  bool failed() const;
  MailboxStats Stats() const;
 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// Adds optional durable store-and-forward to the ordinary direct SharedSync
// link. Local Event packets remain in the native replica until normal peer ACK.
// The caller routes service control bytes to OnBytes before its direct decoder.
class EditorMailboxClient final : public IByteLink {
 public:
  using ApplyDelivery = std::function<bool(std::string const&,
      std::vector<std::uint8_t> const&, Receiver const&)>;
  EditorMailboxClient(IByteLink& direct, IByteLink& service_transport,
      std::string local_uid, std::string service_uid, ApplyDelivery apply,
      std::function<void()> changed = {},
      std::string app_id = kEditorMailboxAppId);
  ~EditorMailboxClient() override;
  void SetReceiver(Receiver receiver) override;
  bool Send(std::string const& destination,
            std::vector<std::uint8_t> const& bytes) override;
  LinkAvailability Availability(std::string const&) const override;
  void SetScope(ae::ObjId document, std::string host,
                std::vector<std::string> members);
  bool OnBytes(std::string const& source,
               std::vector<std::uint8_t> const& bytes);
  void Service(std::uint64_t now_us);
  MailboxStats Stats() const;
 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}  // namespace apptraverse::example::shared_editor
