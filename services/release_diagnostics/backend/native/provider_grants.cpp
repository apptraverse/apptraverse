#include "provider_grants.h"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/x509.h>
#include <chrono>
#include <memory>

namespace note {
namespace {
using Key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
EditorAccountResult Reject(char const* message) { return {false, {}, message}; }
EditorAccountResult Text(std::string const& text) { EditorAccountResult out{true, {}, {}}; out.payload.Text(text); return out; }
std::string Base64(std::span<unsigned char const> bytes) {
  if (bytes.empty()) return {};
  std::string out(4 * ((bytes.size() + 2) / 3), '\0');
  int length = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(out.data()), bytes.data(), static_cast<int>(bytes.size()));
  if (length <= 0) return {};
  out.resize(length);
  for (auto& c : out) { if (c == '+') c = '-'; else if (c == '/') c = '_'; }
  while (!out.empty() && out.back() == '=') out.pop_back();
  return out;
}
bool Uid(std::string const& value) {
  if (value.size() != 36) return false;
  for (std::size_t i = 0; i != value.size(); ++i) {
    if (i == 8 || i == 13 || i == 18 || i == 23) { if (value[i] != '-') return false; }
    else if (!((value[i] >= '0' && value[i] <= '9') || (value[i] >= 'a' && value[i] <= 'f'))) return false;
  }
  return value != "00000000-0000-0000-0000-000000000000";
}
Key ReadKey(fs::path const& root, std::string const& app, AccountSave const& save) {
  auto path = fs::path{"apps"} / app / "provider-config/push-grant-key.der";
  std::optional<Bytes> stored;
  if (!ReadAccountRecord(root / path, stored, 4096)) return {nullptr, EVP_PKEY_free};
  if (stored) {
    unsigned char const* data = stored->data();
    Key key{d2i_AutoPrivateKey(nullptr, &data, stored->size()), EVP_PKEY_free};
    if (!key || data != stored->data() + stored->size() || EVP_PKEY_base_id(key.get()) != EVP_PKEY_ED25519) return {nullptr, EVP_PKEY_free};
    return key;
  }
  std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> context{EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519, nullptr), EVP_PKEY_CTX_free};
  EVP_PKEY* raw{};
  if (!context || EVP_PKEY_keygen_init(context.get()) != 1 || EVP_PKEY_keygen(context.get(), &raw) != 1) return {nullptr, EVP_PKEY_free};
  Key key{raw, EVP_PKEY_free};
  int length = i2d_PrivateKey(key.get(), nullptr);
  if (length <= 0 || length > 4096) return {nullptr, EVP_PKEY_free};
  Bytes bytes(length); auto target = bytes.data();
  if (i2d_PrivateKey(key.get(), &target) != length || !save(path, bytes)) return {nullptr, EVP_PKEY_free};
  return key;
}
EditorAccountResult MintGrant(std::string const& app, std::string const& email,
    std::string const& source_uid, std::string const& role, std::string const& capability,
    std::string const& target, std::uint32_t document, std::string const& target_device,
    std::string const& target_account, fs::path const& root, AccountSave const& save) {
  auto key = ReadKey(root, app, save);
  if (!key) return Reject("Provider signing key unavailable");
  unsigned char random[32]; if (RAND_bytes(random, sizeof random) != 1) return Reject("Provider grant unavailable");
  auto expires = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count() + 300;
  Writer payload; payload.Number(document ? 2 : 1); payload.Text(app); payload.Text(email); payload.Text(source_uid);
  payload.Text(target); payload.Text(capability); payload.Text(role); payload.Number(expires); std::string nonce; constexpr char hex[] = "0123456789abcdef";
  for (auto byte : random) { nonce += hex[byte >> 4]; nonce += hex[byte & 15]; }
  payload.Text(nonce);
  if (document) { payload.Number(document); payload.Text(target_device); payload.Text(target_account); }
  std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context{EVP_MD_CTX_new(), EVP_MD_CTX_free};
  std::size_t length{};
  if (!context || EVP_DigestSignInit(context.get(), nullptr, nullptr, nullptr, key.get()) != 1 ||
      EVP_DigestSign(context.get(), nullptr, &length, payload.bytes.data(), payload.bytes.size()) != 1 || length != 64) return Reject("Provider grant signing failed");
  Bytes signature(length);
  if (EVP_DigestSign(context.get(), signature.data(), &length, payload.bytes.data(), payload.bytes.size()) != 1 || length != 64) return Reject("Provider grant signing failed");
  return Text(Base64(payload.bytes) + "." + Base64(signature));
}
}
EditorAccountResult ReadOrCreateProviderPublicKey(fs::path const& root, std::string const& app, AccountSave const& save) {
  if (!Identifier(app) || app == "console") return Reject("Invalid provider application");
  auto key = ReadKey(root, app, save);
  if (!key) return Reject("Provider signing key unavailable");
    auto length = i2d_PUBKEY(key.get(), nullptr); if (length <= 0 || length > 4096) return Reject("Public key unavailable");
    Bytes bytes(length); auto target_data = bytes.data();
    if (i2d_PUBKEY(key.get(), &target_data) != length) return Reject("Public key unavailable");
    return Text(Base64(bytes));

}
EditorAccountResult HandleProviderGrant(unsigned command, std::string const& app,
    std::string const& email, std::string const& source_uid, std::string const& role,
    Reader& request, fs::path const& root, AccountSave const& save) {
  if (!Identifier(app) || app == "console" || email.empty() || email == "test" || !Uid(source_uid)) return Reject("A real authenticated application account is required");
  std::string capability, target;
  if (command == ProviderPublicKey) {
    if (role != "owner" || !request.Done()) return Reject("Application owner permission is required");
  } else if (command == ProviderGrant) {
    capability = request.Text(32); target = request.Text(36);
    bool allowed = capability == "push-device" || (capability == "push-admin" && role == "owner") ||
        (capability == "push-notify" && (role == "owner" || role == "developer"));
    if (!allowed || !Uid(target) || !request.Done()) return Reject("Provider capability permission denied");
  } else return Reject("Unknown provider grant operation");
  if (command == ProviderPublicKey) return ReadOrCreateProviderPublicKey(root, app, save);
  return MintGrant(app, email, source_uid, role, capability, target, 0, {}, {}, root, save);
}
EditorAccountResult HandleEditorWakeGrant(std::string const& app, std::string const& email,
    std::string const& source_uid, std::string const& role, Reader& request,
    fs::path const& root, AccountSave const& save) {
  auto document = request.Number(); auto target = request.Text(36), service = request.Text(36);
  if (!request.Done() || app != "shared-editor" || email.empty() || email == "test" ||
      !document || document > UINT32_MAX || !Uid(source_uid) || !Uid(target) || !Uid(service) || target == source_uid)
    return Reject("Invalid scoped editor wake request");
  std::string issuer_account, target_account;
  if (!ResolveEditorMemberAccount(root, app, static_cast<std::uint32_t>(document), source_uid, issuer_account) || issuer_account != email ||
      !ResolveEditorMemberAccount(root, app, static_cast<std::uint32_t>(document), target, target_account))
    return Reject("Both devices must be admitted to this document");
  return MintGrant(app, email, source_uid, role, "push-wake", service, static_cast<std::uint32_t>(document), target, target_account, root, save);
}

}
