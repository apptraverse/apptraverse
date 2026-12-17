#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "aether-objects/obj/obj_id.h"
#include "apptraverse/connection_runtime.h"
#include "editor_debug.h"

namespace apptraverse::example::shared_editor {
struct AccountResult {
  bool ok{};
  std::string value, error;
  bool retryable{};
};
// Worker-affine authority capability. Production uses the scoped account
// service; isolated tests supply an explicit authority implementation.
class IEditorAccounts {
 public:
  using Completion = std::function<void(AccountResult)>;
  virtual ~IEditorAccounts() = default;
  virtual void Service(std::uint64_t now_us) = 0;
  virtual void Authenticate(bool register_account, std::string email,
                            std::string password, Completion) = 0;
  virtual void Identity(std::string token, Completion) = 0;
  virtual void OwnDocument(std::string token, ae::ObjId document, Completion) = 0;
  virtual void Invite(std::string token, ae::ObjId document,
                      std::string allowed_email, Completion) = 0;
  virtual void Claim(std::string token, ae::ObjId document, std::string host_uid,
                     std::string invitation, Completion) = 0;
  virtual void Admit(std::string token, ae::ObjId document, std::string peer_uid,
                     std::string grant, Completion) = 0;
  virtual void GooglePublicConfig(Completion done) {
    done({false, {}, "Google sign-in is unavailable"});
  }
  virtual void GoogleChallenge(bool, std::string, Completion done) {
    done({false, {}, "Google sign-in is unavailable"});
  }
  virtual void GoogleChallengeFor(std::string type, bool link, std::string token, Completion done) {
    if(type=="desktop")GoogleChallenge(link,std::move(token),std::move(done));
    else done({false,{},"Google client type is unavailable"});
  }
  virtual void GooglePublicConfigFor(std::string type, Completion done) {
    if(type=="desktop")GooglePublicConfig(std::move(done));
    else done({false,{},"Google client type is unavailable"});
  }
  virtual void GoogleFinish(bool, std::string, std::string, std::string, Completion done) {
    done({false, {}, "Google sign-in is unavailable"});
  }
  virtual void ProviderGrant(std::string, std::string, std::string, Completion done) {
    done({false, {}, "Provider authorization is unavailable"});
  }
  virtual void ProviderPublicKey(std::string, Completion done) {
    done({false, {}, "Provider authorization is unavailable"});
  }
  virtual void WakeGrant(std::string, ae::ObjId, std::string, std::string, Completion done) {
    done({false, {}, "Document wake authorization is unavailable"});
  }
  virtual void EnrollTelemetry(std::string, std::string, std::string, std::string, std::string, std::string, Completion done) {
    done({false,{},"Telemetry enrollment is unavailable"});
  }
  virtual void UploadDiagnostic(std::string, EditorDebugRecord, Completion done) {
    done({false, {}, "Diagnostic upload is unavailable"});
  }
};
using EditorAccountsFactory = std::function<std::unique_ptr<IEditorAccounts>(
    IConnectionTransport&, std::string const&)>;
std::unique_ptr<IEditorAccounts> MakeEditorAccounts(
    IConnectionTransport& transport, std::string service_uid);
std::unique_ptr<IEditorAccounts> MakeScopedEditorAccounts(
    IConnectionTransport& transport, std::string service_uid, std::string application);
}  // namespace apptraverse::example::shared_editor
