#include "service.h"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#define CHECK(x) do { if (!(x)) throw std::runtime_error("Check failed at line " + std::to_string(__LINE__)); } while (false)
using namespace note;

int main() {
  unsetenv("SIMPLENOTE_TEST_ADMIN");
  unsetenv("SIMPLENOTE_BOOTSTRAP_APP"); unsetenv("SIMPLENOTE_BOOTSTRAP_PUSH_PUBLIC_FILE");
  auto root = fs::temp_directory_path() / ("simplenote-test-" + std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directory(root);
  std::ofstream(root / "bootstrap") << "owner@example.test\npassword-for-testing\n";
  std::string uid = "10000000-0000-0000-0000-000000000001";
  std::string second = "10000000-0000-0000-0000-000000000002";
  CHECK(Merge("abc", "Xabc", "abcY") == "XabcY");
  CHECK(Merge("é", "è", "á") == "áè");
  CHECK(!Utf8("\xc0\x80"));
  fs::create_directories(root / "diagnostics");
  Service service{root / "store", {root / "replica"}, root / "bootstrap", root / "diagnostics"};
  auto invoke = [&](std::string const& from, unsigned kind, Writer data) {
    return service.Handle(from, {protocol, kind, "", 0, std::move(data.bytes), 1});
  };
  auto login = [&](std::string_view app, std::string const& from, Command command) {
    Writer request;
    request.Text(app); request.Text("owner@example.test"); request.Text("password-for-testing");
    auto response = invoke(from, command, std::move(request));
    CHECK(response.kind == Reply);
    Reader reader{response.payload};
    return reader.Text(64);
  };
  auto prefix = [](std::string_view app, std::string_view token) {
    Writer request;
    request.Text(app); request.Text(token);
    return request;
  };
  auto token = login("console", uid, Login);
  for (auto key : {"simplenote", "another", "shared-editor"}) {
    auto request = prefix("console", token);
    request.Text(key);
    CHECK(invoke(uid, CreateApp, std::move(request)).kind == Reply);
  }
  auto primary = login("simplenote", uid, Login);
  auto other_device = login("simplenote", second, Login);
  auto another = login("another", second, Login);
  auto sync = [&](std::string_view app, std::string_view session, std::string const& from,
                  unsigned rev, unsigned seq, std::string_view base, std::string_view draft) {
    auto request = prefix(app, session);
    request.Number(rev); request.Number(seq); request.Text(base); request.Text(draft);
    return invoke(from, Sync, std::move(request));
  };
  auto text = [](Frame response) {
    if (response.kind == Error) {
      Reader message{response.payload};
      throw std::runtime_error(message.Text(512));
    }
    DocumentValue document;
    Reader reader{response.payload};
    CHECK(DecodeDocument(reader.Blob(96 * 1024), document));
    CHECK(reader.Done());
    return document;
  };
  CHECK(text(sync("simplenote", primary, uid, 0, 1, "", "one")).text == "one");
  CHECK(text(sync("simplenote", primary, uid, 1, 2, "one", "one two")).text == "one two");
  CHECK(text(sync("simplenote", other_device, second, 1, 1, "one", "zero one")).text == "zero one two");
  CHECK(text(sync("simplenote", other_device, second, 1, 1, "one", "zero one")).revision == 3);
  CHECK(text(sync("simplenote", primary, uid, 0, 0, "", "")).text == "zero one two");
  CHECK(text(sync("another", another, second, 0, 0, "", "")).text.empty());
  CHECK(sync("another", primary, uid, 0, 0, "", "").kind == Error);
  CHECK(sync("simplenote", primary, second, 0, 0, "", "").kind == Error);
  auto release = [&] {
    auto request = prefix("simplenote", primary);
    request.Text("windows"); request.Text("test-1");
    return request;
  };
  auto begin = release();
  begin.Number(3);
  begin.Text("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  begin.Number(1);
  CHECK(invoke(uid, PublishBegin, std::move(begin)).kind == Reply);
  for (int retry = 0; retry < 2; ++retry) {
    auto chunk = release();
    chunk.Number(0); chunk.Text("abc");
    CHECK(invoke(uid, PublishChunk, std::move(chunk)).kind == Reply);
  }
  CHECK(invoke(uid, PublishFinish, release()).kind == Reply);
  auto deployment = release();
  deployment.Text("beta");
  CHECK(invoke(uid, Promote, std::move(deployment)).kind == Reply);
  auto download = prefix("simplenote", other_device);
  download.Text("windows"); download.Text("beta"); download.Text("test-1"); download.Number(0);
  auto available = invoke(second, Download, std::move(download));
  CHECK(available.kind == Reply);
  Reader content{available.payload};
  CHECK(content.Text(3) == "abc" && content.Done());
  auto diagnostics_path = root / "diagnostics/simplenote/windows/test-1";
  fs::create_directories(diagnostics_path);
  std::ofstream(diagnostics_path / "summary.json") << "{\"application\":\"simplenote\",\"log_records\":3}";
  std::string detail(artifact_chunk + 20, 'x');
  std::ofstream(diagnostics_path / "details.snapshot", std::ios::binary) <<
      "00000000-0000-0000-0000-000000000001\n" << detail;
  auto diagnostic = [&](std::string_view scope, std::string_view auth, bool details,
                        unsigned offset = 0, std::string_view generation = "") {
    auto request = prefix(scope, auth);
    request.Text("windows"); request.Text("test-1");
    if (details) { request.Number(offset); request.Text(generation); }
    return request;
  };
  auto summary = invoke(uid, DiagnosticsSummary, diagnostic("simplenote", primary, false));
  CHECK(summary.kind == Reply);
  Reader summary_reader{summary.payload};
  CHECK(summary_reader.Text(48 * 1024) == "{\"application\":\"simplenote\",\"log_records\":3}" && summary_reader.Done());
  CHECK(invoke(uid, DiagnosticsSummary, diagnostic("another", primary, false)).kind == Error);
  CHECK(invoke(second, DiagnosticsSummary, diagnostic("simplenote", primary, false)).kind == Error);
  CHECK(invoke(uid, DiagnosticsSummary, diagnostic("simplenote", "", false)).kind == Error);
  auto first = invoke(uid, DiagnosticsDetails, diagnostic("simplenote", primary, true));
  CHECK(first.kind == Reply);
  Reader part{first.payload};
  auto generation = part.Text(36);
  CHECK(generation.size() == 36 && part.Number() == detail.size());
  CHECK(part.Blob(artifact_chunk).size() == artifact_chunk && part.Done());
  auto last = invoke(uid, DiagnosticsDetails,
      diagnostic("simplenote", primary, true, artifact_chunk, generation));
  CHECK(last.kind == Reply);
  Reader tail{last.payload};
  CHECK(tail.Text(36) == generation && tail.Number() == detail.size());
  CHECK(tail.Blob(artifact_chunk).size() == 20 && tail.Done());
  std::ofstream(diagnostics_path / "details.snapshot", std::ios::binary) <<
      "00000000-0000-0000-0000-000000000002\n" << std::string(detail.size(), 'y');
  CHECK(invoke(uid, DiagnosticsDetails,
      diagnostic("simplenote", primary, true, artifact_chunk, generation)).kind == Error);
  Writer register_viewer;
  register_viewer.Text("simplenote"); register_viewer.Text("viewer@example.test");
  register_viewer.Text("viewer-password-for-testing");
  auto viewer_auth = invoke(second, Register, std::move(register_viewer));
  CHECK(viewer_auth.kind == Reply);
  Reader viewer_response{viewer_auth.payload};
  auto viewer_token = viewer_response.Text(64);
  auto grant = prefix("simplenote", primary);
  grant.Text("viewer@example.test"); grant.Text("viewer");
  CHECK(invoke(uid, Grant, std::move(grant)).kind == Reply);
  CHECK(invoke(second, DiagnosticsSummary, diagnostic("simplenote", viewer_token, false)).kind == Reply);
  CHECK(invoke(second, DiagnosticsDetails, diagnostic("simplenote", viewer_token, true)).kind == Error);
  auto declare = prefix("simplenote", primary);
  declare.Text("windows"); declare.Text("test-1"); declare.Text("product.simplenote"); declare.Text("source-revision-test");
  CHECK(invoke(uid, DeclareTelemetryBuild, std::move(declare)).kind == Reply);
  auto enroll = prefix("simplenote", other_device);
  enroll.Text("windows"); enroll.Text("test-1"); enroll.Text("product.simplenote"); enroll.Text("source-revision-test");
  CHECK(invoke(second, RecordInstall, std::move(enroll)).kind == Reply);
  auto enrollment = root / "store/apps/simplenote/telemetry-bindings/windows/test-1" / second;
  Bytes enrolled;
  CHECK(update_lab::ReadFile(enrollment, enrolled));
  Reader enrollment_record{enrolled};
  CHECK(enrollment_record.Number() == 1 && enrollment_record.Text(64) == "simplenote");
  CHECK(enrollment_record.Text(16) == "windows" && enrollment_record.Text(64) == "test-1");
  CHECK(enrollment_record.Text(256) == "product.simplenote" && enrollment_record.Text(36) == second);
  CHECK(enrollment_record.Text(256) == "source-revision-test");
  enrollment_record.Number(); CHECK(enrollment_record.Done());
  auto wrong_build = prefix("simplenote", other_device);
  wrong_build.Text("windows"); wrong_build.Text("test-1"); wrong_build.Text("other-product"); wrong_build.Text("source-revision-test");
  CHECK(invoke(second, RecordInstall, std::move(wrong_build)).kind == Error);
  auto viewer_declare = prefix("simplenote", viewer_token);
  viewer_declare.Text("windows"); viewer_declare.Text("test-1"); viewer_declare.Text("product.simplenote"); viewer_declare.Text("source-revision-test");
  CHECK(invoke(second, DeclareTelemetryBuild, std::move(viewer_declare)).kind == Error);
  setenv("SIMPLENOTE_TEST_ADMIN", "1", 1);
  auto legacy_test = login("simplenote", uid, Login);
  CHECK(invoke(uid, DiagnosticsSummary, diagnostic("simplenote", legacy_test, false)).kind == Error);
  CHECK(invoke(uid, DiagnosticsDetails, diagnostic("simplenote", legacy_test, true)).kind == Error);
  auto synthetic_declare = prefix("simplenote", legacy_test);
  synthetic_declare.Text("windows"); synthetic_declare.Text("test-2");
  synthetic_declare.Text("product.simplenote"); synthetic_declare.Text("source-revision-test");
  CHECK(invoke(uid, DeclareTelemetryBuild, std::move(synthetic_declare)).kind == Error);
  auto synthetic_enroll = prefix("simplenote", legacy_test);
  synthetic_enroll.Text("windows"); synthetic_enroll.Text("test-1");
  synthetic_enroll.Text("product.simplenote"); synthetic_enroll.Text("source-revision-test");
  CHECK(invoke(uid, RecordInstall, std::move(synthetic_enroll)).kind == Error);
  unsetenv("SIMPLENOTE_TEST_ADMIN");
  auto owner_editor = login("shared-editor", uid, Login);
  Writer peer_login;
  peer_login.Text("shared-editor"); peer_login.Text("viewer@example.test");
  peer_login.Text("viewer-password-for-testing");
  auto peer_login_reply = invoke(second, Login, std::move(peer_login));
  CHECK(peer_login_reply.kind == Reply);
  Reader peer_session{peer_login_reply.payload};
  auto peer_editor = peer_session.Text(64);
  auto own = prefix("shared-editor", owner_editor); own.Number(1234);
  CHECK(invoke(uid, EditorDocument, std::move(own)).kind == Reply);
  auto steal = prefix("shared-editor", peer_editor); steal.Number(1234);
  CHECK(invoke(second, EditorDocument, std::move(steal)).kind == Error);
  auto invite_request = prefix("shared-editor", owner_editor);
  invite_request.Number(1234); invite_request.Text("viewer@example.test");
  auto invitation = invoke(uid, EditorInvite, std::move(invite_request));
  CHECK(invitation.kind == Reply);
  Reader invite_reader{invitation.payload};
  auto invite = invite_reader.Text(64);
  CHECK(invite.size() == 64 && invite_reader.Done());
  auto claim = prefix("shared-editor", peer_editor);
  claim.Number(1234); claim.Text(uid); claim.Text(invite);
  auto claimed = invoke(second, EditorClaim, std::move(claim));
  CHECK(claimed.kind == Reply);
  Reader grant_reader{claimed.payload};
  auto grant_token = grant_reader.Text(64);
  CHECK(grant_token.size() == 64 && grant_reader.Done());
  auto admission_request = [&](unsigned doc, std::string_view peer) {
    auto admission = prefix("shared-editor", owner_editor);
    admission.Number(doc); admission.Text(peer); admission.Text(grant_token);
    return admission;
  };
  auto admitted = invoke(uid, EditorAdmission, admission_request(1234, second));
  CHECK(admitted.kind == Reply);
  Reader admitted_account{admitted.payload};
  CHECK(admitted_account.Text(254) == "viewer@example.test" && admitted_account.Done());
  CHECK(invoke(uid, EditorAdmission, admission_request(1235, second)).kind == Error);
  CHECK(invoke(uid, EditorAdmission, admission_request(1234, "10000000-0000-0000-0000-000000000003")).kind == Error);
  auto account = invoke(second, AccountIdentity, prefix("shared-editor", peer_editor));
  CHECK(account.kind == Reply);
  Reader account_reader{account.payload};
  CHECK(account_reader.Text(254) == "viewer@example.test" && account_reader.Done());
  auto wrong_claim = prefix("shared-editor", owner_editor);
  wrong_claim.Number(1234); wrong_claim.Text(uid); wrong_claim.Text(invite);
  CHECK(invoke(uid, EditorClaim, std::move(wrong_claim)).kind == Error);
  auto synthetic_provider = prefix("simplenote", legacy_test); synthetic_provider.Text("desktop");
  CHECK(invoke(uid, GoogleStatus, std::move(synthetic_provider)).kind == Error);
  CHECK(invoke(uid, ProviderPublicKey, prefix("simplenote", legacy_test)).kind == Error);
  // Per-app owner provisioning, independent desktop/web clients and rotation.
  auto provider = [&](std::string_view auth, std::uint64_t generation, std::string_view type, std::string_view client) {
    auto data = prefix("shared-editor", auth); data.Number(generation); data.Text(type); data.Text(client); return data;
  };
  auto status = [&](std::string_view auth, std::string_view type) { auto data = prefix("shared-editor", auth); data.Text(type); return data; };
  auto json = [](Frame const& response) { CHECK(response.kind == Reply); Reader data{response.payload}; auto value = data.Text(4096); CHECK(data.Done()); return value; };
  std::string desktop = "isolated-desktop.apps.googleusercontent.com", web = "isolated-web.apps.googleusercontent.com";
  CHECK(invoke(second, GoogleConfigure, provider(peer_editor, 0, "desktop", desktop)).kind == Error);
  CHECK(invoke(uid, GoogleConfigure, provider(primary, 0, "desktop", desktop)).kind == Error); // Other-app token.
  CHECK(invoke(second, GoogleConfigure, provider(owner_editor, 0, "desktop", desktop)).kind == Error); // Other endpoint.
  CHECK(json(invoke(uid, GoogleConfigure, provider(owner_editor, 0, "desktop", desktop))).find(desktop) != std::string::npos);
  CHECK(json(invoke(uid, GoogleConfigure, provider(owner_editor, 0, "web", web))).find(web) != std::string::npos);
  CHECK(invoke(uid, GoogleConfigure, provider(owner_editor, 0, "desktop", web)).kind == Error); // Stale generation.
  auto rotated = "rotated-desktop.apps.googleusercontent.com";
  CHECK(invoke(uid, GoogleConfigure, provider(owner_editor, 1, "desktop", rotated)).kind == Reply);
  CHECK(json(invoke(uid, GoogleStatus, status(owner_editor, "web"))).find(web) != std::string::npos);
  CHECK(json(invoke(uid, GoogleStatus, status(owner_editor, "desktop"))).find(rotated) != std::string::npos);
  auto remove = prefix("shared-editor", owner_editor); remove.Number(2); remove.Text("desktop");
  CHECK(json(invoke(uid, GoogleDisable, std::move(remove))).find("\"configured\":false") != std::string::npos);
  CHECK(json(invoke(uid, GoogleStatus, status(owner_editor, "web"))).find(web) != std::string::npos);
  auto public_config = Writer{}; public_config.Text("shared-editor"); public_config.Text("web");
  CHECK(json(invoke(second, GooglePublicConfig, std::move(public_config))).find(web) != std::string::npos);
  auto native_parent = prefix("shared-editor", owner_editor); native_parent.Number(0); native_parent.Text(second);
  CHECK(invoke(uid, RegistrationConfigure, std::move(native_parent)).kind == Reply);
  CHECK(json(invoke(uid, RegistrationStatus, prefix("shared-editor", owner_editor))).find(second) != std::string::npos);
  CHECK(invoke(second, RegistrationStatus, prefix("shared-editor", peer_editor)).kind == Error);
  auto native_reset = prefix("shared-editor", owner_editor); native_reset.Number(1);
  CHECK(invoke(uid, RegistrationReset, std::move(native_reset)).kind == Reply);
  auto provider_role = prefix("shared-editor", owner_editor); provider_role.Text("viewer@example.test"); provider_role.Text("developer");
  CHECK(invoke(uid, Grant, std::move(provider_role)).kind == Reply);
  CHECK(invoke(second, GoogleConfigure, provider(peer_editor, 0, "desktop", desktop)).kind == Error);
  auto capability = [&](std::string_view app, std::string_view auth, std::string_view cap) {
    auto data = prefix(app, auth); data.Text(cap); data.Text(uid); return data;
  };
  CHECK(invoke(second, ProviderGrant, capability("shared-editor", peer_editor, "push-admin")).kind == Error);
  CHECK(invoke(second, ProviderGrant, capability("shared-editor", peer_editor, "push-notify")).kind == Reply);
  CHECK(invoke(second, ProviderGrant, capability("shared-editor", peer_editor, "push-device")).kind == Reply);
  CHECK(invoke(uid, ProviderGrant, capability("shared-editor", primary, "push-admin")).kind == Error);
  CHECK(invoke(uid, ProviderPublicKey, prefix("shared-editor", owner_editor)).kind == Reply);
  auto ordinary_role = prefix("shared-editor", owner_editor); ordinary_role.Text("viewer@example.test"); ordinary_role.Text("viewer");
  CHECK(invoke(uid, Grant, std::move(ordinary_role)).kind == Reply);
  std::string third = "10000000-0000-0000-0000-000000000003";
  Writer ordinary_register; ordinary_register.Text("shared-editor"); ordinary_register.Text("third@example.test"); ordinary_register.Text("ordinary-password-for-test");
  auto ordinary_reply = invoke(third, Register, std::move(ordinary_register)); CHECK(ordinary_reply.kind == Reply);
  Reader ordinary_auth{ordinary_reply.payload}; auto third_token = ordinary_auth.Text(64);
  auto third_invite = prefix("shared-editor", owner_editor); third_invite.Number(1234); third_invite.Text("third@example.test");
  auto third_invited = invoke(uid, EditorInvite, std::move(third_invite)); CHECK(third_invited.kind == Reply);
  Reader third_invitation{third_invited.payload}; auto third_secret = third_invitation.Text(64);
  auto third_claim = prefix("shared-editor", third_token); third_claim.Number(1234); third_claim.Text(uid); third_claim.Text(third_secret);
  auto third_claimed = invoke(third, EditorClaim, std::move(third_claim)); CHECK(third_claimed.kind == Reply);
  Reader third_claim_token{third_claimed.payload}; auto third_grant = third_claim_token.Text(64);
  auto third_admit = prefix("shared-editor", owner_editor); third_admit.Number(1234); third_admit.Text(third); third_admit.Text(third_grant);
  CHECK(invoke(uid, EditorAdmission, std::move(third_admit)).kind == Reply);
  auto wake = [&](std::string_view token, unsigned doc, std::string_view target) {
    auto data = prefix("shared-editor", token); data.Number(doc); data.Text(target); data.Text(uid); return data;
  };
  CHECK(invoke(second, EditorWakeGrant, wake(peer_editor,1234,third)).kind == Reply);
  CHECK(invoke(third, EditorWakeGrant, wake(third_token,1234,second)).kind == Reply);
  CHECK(invoke(second, EditorWakeGrant, wake(peer_editor,1235,third)).kind == Error);
  CHECK(invoke(second, EditorWakeGrant, wake(peer_editor,1234,"10000000-0000-0000-0000-000000000004")).kind == Error);
  CHECK(invoke(second, ProviderGrant, capability("shared-editor",peer_editor,"push-notify")).kind == Error); // No broad send for collaborators.
  CHECK(service.Backup(root / "backups"));
  Service recovered{root / "replica", {}, root / "bootstrap"};
  CHECK(recovered.Handle(second,{protocol,EditorWakeGrant,"",0,wake(peer_editor,1234,third).bytes,14}).kind == Reply);
  auto resumed_admission = admission_request(1234, second);
  CHECK(recovered.Handle(uid, {protocol, EditorAdmission, "", 0,
      std::move(resumed_admission.bytes), 3}).kind == Reply);
  auto saved = prefix("simplenote", primary);
  saved.Number(0); saved.Number(0); saved.Text(""); saved.Text("");
  CHECK(text(recovered.Handle(uid, {protocol, Sync, "", 0, std::move(saved.bytes), 2})).text == "zero one two");
  for (auto const& epoch : {std::pair{std::string{"epoch-r0"},std::string(64,'a')},std::pair{std::string{"epoch-r1"},std::string(64,'b')}}) {
    auto declared=prefix("simplenote",primary); declared.Text("windows"); declared.Text(epoch.first);
    declared.Text("shared-editor"); declared.Text("same-real-source-commit"); declared.Text(epoch.second);
    CHECK(invoke(uid,DeclareTelemetryBuild,std::move(declared)).kind==Reply);
    auto enrolled=prefix("simplenote",primary); enrolled.Text("windows"); enrolled.Text(epoch.first);
    enrolled.Text("shared-editor"); enrolled.Text("same-real-source-commit"); enrolled.Text(epoch.second);
    CHECK(invoke(uid,RecordInstall,std::move(enrolled)).kind==Reply);
    auto wrong_epoch=prefix("simplenote",primary); wrong_epoch.Text("windows"); wrong_epoch.Text(epoch.first);
    wrong_epoch.Text("shared-editor"); wrong_epoch.Text("same-real-source-commit"); wrong_epoch.Text(std::string(64,'c'));
    CHECK(invoke(uid,RecordInstall,std::move(wrong_epoch)).kind==Error);
  }
  // Opt-in deployment bootstrap uses ordinary workspace owner records.
  setenv("SIMPLENOTE_BOOTSTRAP_APP", "fresh-editor", 1);
  auto public_anchor = fs::absolute(root / "fresh-public.properties");
  setenv("SIMPLENOTE_BOOTSTRAP_PUSH_PUBLIC_FILE", public_anchor.c_str(), 1);
  Service fresh{root / "fresh-store", {root / "fresh-replica"}, root / "bootstrap"};
  CHECK(fresh.StartupReady());
  CHECK(fs::exists(root / "fresh-store/apps/fresh-editor/enabled") && fs::exists(root / "fresh-replica/apps/fresh-editor/enabled"));
  Bytes anchor; CHECK(update_lab::ReadFile(public_anchor, anchor));
  CHECK(std::string(anchor.begin(), anchor.end()).starts_with("fresh-editor="));
  Service fresh_again{root / "fresh-store", {root / "fresh-replica"}, root / "bootstrap"};
  CHECK(fresh_again.StartupReady());
  Bytes same_anchor; CHECK(update_lab::ReadFile(public_anchor, same_anchor) && same_anchor == anchor);
  Writer fresh_login; fresh_login.Text("fresh-editor"); fresh_login.Text("owner@example.test"); fresh_login.Text("password-for-testing");
  auto fresh_reply = fresh.Handle(uid, {protocol, Login, "", 0, std::move(fresh_login.bytes), 10});
  CHECK(fresh_reply.kind == Reply); Reader fresh_auth{fresh_reply.payload}; auto fresh_token = fresh_auth.Text(64);
  auto fresh_key = fresh.Handle(uid, {protocol, ProviderPublicKey, "", 0, prefix("fresh-editor", fresh_token).bytes, 11});
  CHECK(fresh_key.kind == Reply); Reader key_reader{fresh_key.payload};
  CHECK(std::string(anchor.begin(), anchor.end()) == "fresh-editor=" + key_reader.Text(4096) + "\n");
  unsetenv("SIMPLENOTE_BOOTSTRAP_PUSH_PUBLIC_FILE");
  std::ofstream(root / "foreign-bootstrap") << "foreign-owner@example.test\nforeign-password-for-testing\n";
  setenv("SIMPLENOTE_BOOTSTRAP_APP", "shared-editor", 1);
  Bytes enabled_before; CHECK(update_lab::ReadFile(root / "store/apps/shared-editor/enabled", enabled_before));
  Service foreign_bootstrap{root / "store", {}, root / "foreign-bootstrap"};
  CHECK(foreign_bootstrap.StartupReady());
  auto original_owner = foreign_bootstrap.Handle(uid, {protocol, GoogleStatus, "", 0, status(owner_editor, "web").bytes, 12});
  CHECK(original_owner.kind == Reply); // Original owner and session unchanged.
  auto foreign_anchor = fs::absolute(root / "foreign-public.properties");
  setenv("SIMPLENOTE_BOOTSTRAP_PUSH_PUBLIC_FILE", foreign_anchor.c_str(), 1);
  Service denied_foreign_export{root / "store", {}, root / "foreign-bootstrap"};
  CHECK(!denied_foreign_export.StartupReady() && !fs::exists(foreign_anchor));
  unsetenv("SIMPLENOTE_BOOTSTRAP_PUSH_PUBLIC_FILE");
  for (auto bad : {"console", "../outside", ""}) {
    setenv("SIMPLENOTE_BOOTSTRAP_APP", bad, 1);
    Service invalid{root / "store", {}, root / "bootstrap"}; CHECK(!invalid.StartupReady());
  }
  fs::create_directories(root / "store/apps/partial-workspace");
  setenv("SIMPLENOTE_BOOTSTRAP_APP", "partial-workspace", 1);
  Service partial{root / "store", {}, root / "bootstrap"}; CHECK(!partial.StartupReady());
  unsetenv("SIMPLENOTE_BOOTSTRAP_APP");
  fs::remove_all(root);
  std::cout << "Shared Node, offline merge, duplicate replay, tenant boundary, replica restore, release distribution and authenticated scoped diagnostics passed\n";
}
