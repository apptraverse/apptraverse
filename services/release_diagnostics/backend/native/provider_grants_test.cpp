#include "provider_grants.h"
#include <openssl/evp.h>
#include <openssl/x509.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
#define CHECK(x) do { if (!(x)) { std::cerr << "provider grant line " << __LINE__ << "\n"; std::abort(); } } while (false)
using namespace note;
Bytes Decode(std::string text) {
  for (auto& c : text) { if (c == '-') c = '+'; else if (c == '_') c = '/'; }
  std::size_t padding = (4 - text.size() % 4) % 4; text.append(padding, '=');
  Bytes out(3 * (text.size() / 4)); auto size = EVP_DecodeBlock(out.data(), reinterpret_cast<unsigned char const*>(text.data()), text.size());
  CHECK(size >= static_cast<int>(padding)); out.resize(size - padding); return out;
}
int main(int argc, char** argv) {
  bool fixture = argc == 3 && std::string{argv[1]} == "--fixture";
  CHECK(argc == 1 || fixture);
  auto parent = fs::absolute(fs::temp_directory_path());
  auto root = fixture ? fs::absolute(argv[2]) : parent / ("provider-grant-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  CHECK(!fs::exists(root)); fs::create_directories(root);
  fs::permissions(root, fs::perms::owner_all);
  auto save = [&](fs::path const& name, Bytes const& bytes) { auto path = root / name;
    if (!update_lab::AtomicWrite(path, bytes)) return false;
    std::error_code error; fs::permissions(path, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, error); return !error; };
  std::string sender = "10000000-0000-0000-0000-000000000001", service = "10000000-0000-0000-0000-000000000002";
  auto call = [&](unsigned command, std::string role, std::string capability) {
    Writer data; if (command == ProviderGrant) { data.Text(capability); data.Text(service); }
    Reader in{data.bytes}; return HandleProviderGrant(command, "shared-editor", "owner@example.test", sender, role, in, root, save); };
  auto text = [](EditorAccountResult result) { CHECK(result.ok); Reader in{result.payload.bytes}; auto value = in.Text(8192); CHECK(in.Done()); return value; };
  CHECK(!call(ProviderGrant, "viewer", "push-admin").ok);
  CHECK(!call(ProviderGrant, "developer", "push-admin").ok);
  CHECK(!call(ProviderPublicKey, "developer", "").ok);
  auto public_key = text(call(ProviderPublicKey, "owner", ""));
  CHECK(public_key == text(call(ProviderPublicKey, "owner", ""))); // Durable key.
  auto grant = text(call(ProviderGrant, "owner", "push-admin"));
  auto split = grant.find('.'); CHECK(split != grant.npos);
  auto payload = Decode(grant.substr(0, split)), signature = Decode(grant.substr(split + 1)), der = Decode(public_key);
  unsigned char const* cursor = der.data(); EVP_PKEY* key = d2i_PUBKEY(nullptr, &cursor, der.size()); CHECK(key && cursor == der.data() + der.size());
  EVP_MD_CTX* context = EVP_MD_CTX_new(); CHECK(context);
  CHECK(EVP_DigestVerifyInit(context, nullptr, nullptr, nullptr, key) == 1);
  CHECK(EVP_DigestVerify(context, signature.data(), signature.size(), payload.data(), payload.size()) == 1);
  payload.back() ^= 1;
  CHECK(EVP_DigestVerify(context, signature.data(), signature.size(), payload.data(), payload.size()) != 1); payload.back() ^= 1;
  EVP_MD_CTX_free(context); EVP_PKEY_free(key);
  Reader value{payload}; CHECK(value.Number() == 1 && value.Text(64) == "shared-editor" && value.Text(254) == "owner@example.test");
  CHECK(value.Text(36) == sender && value.Text(36) == service && value.Text(32) == "push-admin" && value.Text(16) == "owner");
  auto expiry = value.Number(); auto now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  CHECK(expiry >= now + 295 && expiry <= now + 300 && value.Text(64).size() == 64 && value.Done());
  if (fixture) {
    std::string keys = "shared-editor=" + public_key + "\n";
    CHECK(save("keys.properties", Bytes(keys.begin(), keys.end())));
    CHECK(save("grant.txt", Bytes(grant.begin(), grant.end())));
    std::cout << "PROVIDER_GRANT_FIXTURE_READY\n";
  } else {
    CHECK(save("apps/shared-editor/provider-config/push-grant-key.der", Bytes{1,2,3}));
    CHECK(!call(ProviderPublicKey, "owner", "").ok); // Malformed stored key never silently replaced.
    CHECK(root.is_absolute() && root.parent_path() == parent && root.filename().string().starts_with("provider-grant-test-"));
    fs::remove_all(root); std::cout << "PROVIDER_GRANT_PASS\n";
  }
}
