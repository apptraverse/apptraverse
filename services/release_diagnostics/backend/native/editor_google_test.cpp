#include "editor_google.h"
#include "google_provision.h"
#include <fstream>
#include <chrono>
#include <iostream>
#include <cstdlib>

#define CHECK(value) do { if (!(value)) { std::cerr << "Google check failed line " << __LINE__ << "\n"; std::abort(); } } while (false)
using namespace note;
int main() {
  auto const parent = fs::absolute(fs::temp_directory_path());
  auto const root = parent / ("shared-editor-google-test-" + std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  CHECK(root.is_absolute() && fs::equivalent(root.parent_path(), parent));
  CHECK(!fs::exists(root)); fs::create_directories(root);
  std::string const host = "10000000-0000-0000-0000-000000000001";
  std::string const peer = "10000000-0000-0000-0000-000000000002";
  std::string subject = "verified-google-subject";
  unsigned verified = 0, sessions = 0;
  auto save = [&](fs::path const& path, Bytes const& bytes) { return update_lab::AtomicWrite(root / path, bytes); };
  GoogleAccountConfig config{"isolated-public-client.apps.googleusercontent.com",
      [&](auto const& token, auto const& nonce) -> std::optional<GoogleSubject> {
        ++verified;
        if (token != "signed-test-identity" || nonce.size() != 64) return {};
        return GoogleSubject{"https://accounts.google.com", subject};
      }};
  auto issue = [&](std::string const& email) {
    CHECK(email == "owner@example.test"); ++sessions; return std::string(64, 'a');
  };
  auto call = [&](unsigned command, unsigned mode, std::string account,
                  std::string uid, std::uint64_t request_id, Writer data) {
    Reader reader{data.bytes};
    return HandleGoogleAccountCommand(command, mode, "shared-editor", account, uid,
        request_id, reader, root, save, issue, config);
  };
  auto challenge = [&](unsigned mode, std::string account, std::string uid, unsigned request) {
    auto result = call(GoogleChallenge, mode, account, uid, request, {});
    CHECK(result.ok); Reader response{result.payload.bytes}; auto nonce = response.Text(64);
    CHECK(response.Done() && nonce.size() == 64); return nonce;
  };
  auto proof = [](std::string nonce, std::string token = "signed-test-identity") {
    Writer data; data.Text(nonce); data.Text(token); return data;
  };
  auto unlinked = challenge(0, {}, host, 1);
  CHECK(!call(GoogleFinish, 0, {}, host, 2, proof(unlinked)).ok);
  CHECK(sessions == 0);  // No implicit email-based account match or creation.
  auto nonce = challenge(1, "owner@example.test", host, 3);
  CHECK(!call(GoogleFinish, 1, "owner@example.test", peer, 4, proof(nonce)).ok);
  CHECK(!call(GoogleFinish, 0, {}, host, 4, proof(nonce)).ok);
  CHECK(call(GoogleFinish, 1, "owner@example.test", host, 4, proof(nonce)).ok);
  CHECK(sessions == 1);
  auto const calls = verified;
  CHECK(call(GoogleFinish, 1, "owner@example.test", host, 4, proof(nonce)).ok);
  CHECK(sessions == 1 && verified == calls);  // Exact lost-reply retry.
  CHECK(!call(GoogleFinish, 1, "owner@example.test", host, 5, proof(nonce)).ok);
  CHECK(!call(GoogleFinish, 1, "owner@example.test", host, 4, proof(nonce, "other-proof")).ok);
  auto login = challenge(0, {}, peer, 6);
  CHECK(call(GoogleFinish, 0, {}, peer, 7, proof(login)).ok);
  CHECK(sessions == 2);
  auto conflict = challenge(1, "another@example.test", peer, 8);
  CHECK(!call(GoogleFinish, 1, "another@example.test", peer, 9, proof(conflict)).ok);
  subject = "another-google-subject";
  auto different = challenge(0, {}, peer, 10);
  CHECK(!call(GoogleFinish, 0, {}, peer, 11, proof(different)).ok);
  CHECK(sessions == 2);
  auto expired = challenge(0, {}, peer, 12);
  Writer record; record.Number(1); record.Number(0); record.Text(peer);
  record.Number(0); record.Text(""); record.Number(0); record.Text(""); record.Text("");
  save(fs::path{"apps/shared-editor/google-challenges"} / expired, record.bytes);
  CHECK(!call(GoogleFinish, 0, {}, peer, 13, proof(expired)).ok);
  // Exercise production config selection with a deliberately isolated verifier
  // process. Crypto/official issuer validation is covered by google_oidc tests.
  auto helper = root / "isolated-verifier.py";
  std::ofstream(helper) << "import sys\na=sys.argv\ni=a[a.index('--client-id')+1]\nn=a[a.index('--nonce')+1]\nt=sys.stdin.read()\nif t!=i+'|'+n: sys.exit(1)\nprint('https://accounts.google.com')\nprint('isolated-sub')\n";
  setenv("APPTRAVERSE_EDITOR_GOOGLE_VERIFIER", helper.c_str(), 1);
  setenv("APPTRAVERSE_EDITOR_GOOGLE_PYTHON", "/usr/bin/python3", 1);
  auto configure = [&](std::string type, std::string id, unsigned generation) {
    Writer data; data.Number(generation); data.Text(type); data.Text(id); Reader in{data.bytes};
    return HandleProviderProvision(GoogleConfigure, "shared-editor", "owner@example.test", "owner", in, root, save);
  };
  std::string desktop_id = "desktop-fixture.apps.googleusercontent.com", web_id = "web-fixture.apps.googleusercontent.com";
  CHECK(configure("desktop", desktop_id, 0).ok);
  CHECK(configure("web", web_id, 0).ok);
  config = ProductionGoogleAccountConfig(root, "shared-editor", save, "desktop");
  CHECK(config.client_id == desktop_id && config.generation == 1);
  auto desktop_nonce = challenge(1, "owner@example.test", host, 20);
  auto old_config = config;
  auto web_config = ProductionGoogleAccountConfig(root, "shared-editor", save, "web");
  CHECK(web_config.client_id == web_id && web_config.generation == 1);
  config = web_config;
  auto web_nonce = challenge(1, "owner@example.test", host, 21);
  CHECK(configure("desktop", "desktop-rotated.apps.googleusercontent.com", 1).ok);
  config = ProductionGoogleAccountConfig(root, "shared-editor", save, "desktop");
  CHECK(!call(GoogleFinish, 1, "owner@example.test", host, 22, proof(desktop_nonce, desktop_id + "|" + desktop_nonce)).ok);
  CHECK(!old_config.verify(desktop_id + "|" + desktop_nonce, desktop_nonce)); // Saved generation changed, even a retained verifier fails.
  config = ProductionGoogleAccountConfig(root, "shared-editor", save, "web");
  CHECK(call(GoogleFinish, 1, "owner@example.test", host, 23, proof(web_nonce, web_id + "|" + web_nonce)).ok);
  auto mismatch = challenge(1, "owner@example.test", host, 24);
  CHECK(!call(GoogleFinish, 1, "owner@example.test", host, 25, proof(mismatch, desktop_id + "|" + mismatch)).ok);
  CHECK(!ProductionGoogleAccountConfig(root, "another-app", save, "web").verify);
  // iOS is separately provisioned; its challenge never accepts desktop/web audiences.
  std::string ios_id = "ios-fixture.apps.googleusercontent.com";
  CHECK(configure("ios", ios_id, 0).ok);
  config = ProductionGoogleAccountConfig(root, "shared-editor", save, "ios");
  CHECK(config.client_type == "ios" && config.client_id == ios_id && config.generation == 1);
  auto ios_nonce = challenge(1, "owner@example.test", host, 30);
  auto ios_proof = proof(ios_nonce, ios_id + "|" + ios_nonce);
  Reader typed_ios{ios_proof.bytes}; CHECK(GoogleProofClientType(root, "shared-editor", typed_ios) == "ios");
  config = ProductionGoogleAccountConfig(root, "shared-editor", save, "web");
  CHECK(!call(GoogleFinish, 1, "owner@example.test", host, 31, ios_proof).ok);
  config = ProductionGoogleAccountConfig(root, "shared-editor", save, "ios");
  CHECK(!call(GoogleFinish, 1, "owner@example.test", host, 31, proof(ios_nonce, web_id + "|" + ios_nonce)).ok);
  auto ios_valid = challenge(1, "owner@example.test", host, 32);
  CHECK(call(GoogleFinish, 1, "owner@example.test", host, 33, proof(ios_valid, ios_id + "|" + ios_valid)).ok);
  CHECK(call(GoogleFinish, 1, "owner@example.test", host, 33, proof(ios_valid, ios_id + "|" + ios_valid)).ok);
  Writer disable; disable.Number(1); disable.Text("web"); Reader disabled{disable.bytes};
  CHECK(HandleProviderProvision(GoogleDisable, "shared-editor", "owner@example.test", "owner", disabled, root, save).ok);
  CHECK(!ProductionGoogleAccountConfig(root, "shared-editor", save, "web").verify);
  unsetenv("APPTRAVERSE_EDITOR_GOOGLE_VERIFIER"); unsetenv("APPTRAVERSE_EDITOR_GOOGLE_PYTHON");
  CHECK(root.is_absolute() && fs::equivalent(root.parent_path(), parent));
  CHECK(root.filename().string().starts_with("shared-editor-google-test-"));
  fs::remove_all(root);
  std::cout << "PASS Google explicit issuer/sub linking, endpoint nonce, expiry and lost-reply idempotence\n";
}
