#include "editor_google.h"
#include <chrono>
#include <iostream>
#include <stdexcept>

#define CHECK(value) do { if (!(value)) throw std::runtime_error("Google check failed line " + std::to_string(__LINE__)); } while (false)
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
  auto save = [&](fs::path const& path, Bytes const& bytes) { CHECK(update_lab::AtomicWrite(root / path, bytes)); };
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
  CHECK(root.is_absolute() && fs::equivalent(root.parent_path(), parent));
  CHECK(root.filename().string().starts_with("shared-editor-google-test-"));
  fs::remove_all(root);
  std::cout << "PASS Google explicit issuer/sub linking, endpoint nonce, expiry and lost-reply idempotence\n";
}
