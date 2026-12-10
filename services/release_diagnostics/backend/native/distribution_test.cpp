#include "service.h"
#include "distribution.h"
#include "distribution_cli.h"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sys/stat.h>
#define CHECK(x) do { if (!(x)) { std::cerr << "Check failed at line " << __LINE__ << '\n'; std::abort(); } } while (false)
using namespace note;

int main() {
  umask(0077);
  unsetenv("SIMPLENOTE_TEST_ADMIN"); unsetenv("SIMPLENOTE_BOOTSTRAP_APP");
  unsetenv("SIMPLENOTE_BOOTSTRAP_PUSH_PUBLIC_FILE");
  auto root = fs::temp_directory_path() / ("distribution-test-" + std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directories(root / "distribution/apps/app-shared-editor");
  fs::create_directories(root / "distribution/apps/app-approved");
  fs::create_directories(root / "distribution/apps/app-update-lab");
  fs::create_directories(root / "distribution/apps/app-claimed");
  CHECK(update_lab::AtomicWrite(root / "distribution/apps/app-update-lab/catalog.bin", Bytes{'o','l','d'}));
  std::ofstream(root / "distribution-apps.conf")
      << "shared-editor=owner@example.test|" << (root / "distribution/apps/app-shared-editor").string() << '\n'
      << "approved=owner@example.test|" << (root / "distribution/apps/app-approved").string() << '\n'
      << "claimed=viewer@example.test|" << (root / "distribution/apps/app-claimed").string() << '\n';
  std::ofstream(root / "bootstrap") << "owner@example.test\nprivate-test-password\n";
  setenv("SIMPLENOTE_DISTRIBUTION_APPS_FILE", (root / "distribution-apps.conf").c_str(), 1);
  auto service = std::make_unique<Service>(root / "accounts", std::vector<fs::path>{root / "replica"}, root / "bootstrap");
  auto owner_uid = std::string{"10000000-0000-0000-0000-000000000001"};
  auto viewer_uid = std::string{"10000000-0000-0000-0000-000000000002"};
  auto developer_uid = std::string{"10000000-0000-0000-0000-000000000003"};
  std::uint64_t sequence = 0;
  auto invoke = [&](std::string const& uid, unsigned kind, Writer data) {
    return service->Handle(uid, {protocol, kind, "", 0, std::move(data.bytes), ++sequence});
  };
  auto login = [&](std::string const& app, std::string const& email, std::string const& uid, bool registration = false) {
    Writer data; data.Text(app); data.Text(email); data.Text("private-test-password");
    auto frame = invoke(uid, registration ? Register : Login, std::move(data)); CHECK(frame.kind == Reply);
    Reader in{frame.payload}; auto token = in.Text(64); CHECK(in.Done()); return token;
  };
  auto prefix = [](std::string const& app, std::string const& token) {
    Writer data; data.Text(app); data.Text(token); return data;
  };
  auto console = login("console", "owner@example.test", owner_uid);
  for (auto const& app : {"shared-editor", "foreign", "approved", "update-lab", "claimed"}) {
    auto data = prefix("console", console); data.Text(app);
    CHECK(invoke(owner_uid, CreateApp, std::move(data)).kind == Reply);
  }
  auto owner = login("shared-editor", "owner@example.test", owner_uid);
  auto viewer = login("shared-editor", "viewer@example.test", viewer_uid, true);
  auto developer = login("shared-editor", "developer@example.test", developer_uid, true);
  auto foreign = login("foreign", "owner@example.test", owner_uid);
  auto approved = login("approved", "owner@example.test", owner_uid);
  auto claimed_lab = login("update-lab", "owner@example.test", owner_uid);
  auto claimed_owner = login("claimed", "owner@example.test", owner_uid);
  auto viewer_grant = prefix("shared-editor", owner); viewer_grant.Text("viewer@example.test"); viewer_grant.Text("viewer");
  CHECK(invoke(owner_uid, Grant, std::move(viewer_grant)).kind == Reply);
  auto grant = prefix("shared-editor", owner); grant.Text("developer@example.test"); grant.Text("developer");
  CHECK(invoke(owner_uid, Grant, std::move(grant)).kind == Reply);
  auto fake_owner = prefix("claimed", claimed_owner); fake_owner.Text("viewer@example.test"); fake_owner.Text("owner");
  CHECK(invoke(owner_uid, Grant, std::move(fake_owner)).kind == Reply);
  auto claimant = login("claimed", "viewer@example.test", viewer_uid);
  auto claim_read = prefix("claimed", claimant); claim_read.Text("stable");
  CHECK(invoke(viewer_uid, DistributionManifest, std::move(claim_read)).kind == Error);
  auto authenticated = [&] { return prefix("shared-editor", developer); };
  Bytes response;
  auto call = [&](unsigned command, Writer data) {
    auto frame = invoke(developer_uid, command, std::move(data)); response = std::move(frame.payload);
    if (frame.kind != Reply) { Reader in{response}; std::cerr << in.Text(512) << '\n'; }
    return frame.kind == Reply;
  };
  auto run = [&](std::string const& command, std::vector<std::string> arguments) {
    return DistributionCli(command, arguments, authenticated, call, response);
  };
  auto store = update_lab::AppStore(root / "distribution", "shared-editor");
  update_lab::Catalog catalog{update_lab::kCatalogFormat, 0,
      {{0, 0, "supply/0", {{"en", "", 1, 0}}}},
      {{"supply/0", 3, "images/R0/full.ats"},
       {"executable/linux-x64/0", 3, "images/R0/linux-x64/update.ats"}},
      {{"linux-x64", {0}}}, {{0, {0}}}};
  auto local = root / "prepared";
  CHECK(update_lab::AtomicWrite(local / "images/R0/full.ats", Bytes{'s','u','p'}));
  CHECK(update_lab::AtomicWrite(local / "images/R0/linux-x64/update.ats", Bytes{'e','x','e'}));
  Bytes large(artifact_chunk * 2 + 17);
  for (std::size_t n = 0; n < large.size(); ++n) large[n] = static_cast<std::uint8_t>(n * 17);
  catalog.components.push_back({"fixture/large", large.size(), "fixtures/large.ats"});
  CHECK(update_lab::AtomicWrite(local / "fixtures/large.ats", large));
  auto old_catalog = update_lab::Encode(catalog);
  CHECK(update_lab::AtomicWrite(local / "catalog.bin", old_catalog));
  std::vector<DistributionFile> descriptor{{"catalog.bin", old_catalog.size()}, {"fixtures/large.ats", large.size()},
      {"images/R0/full.ats", 3}, {"images/R0/linux-x64/update.ats", 3}};
  auto begin = authenticated(); begin.Text("r0"); begin.Blob(EncodeDistributionFiles(descriptor));
  CHECK(call(DistributionBegin, std::move(begin)));
  auto partial = authenticated(); partial.Text("r0"); partial.Text("images/R0/full.ats"); partial.Number(0); partial.Blob(Bytes{'s'});
  CHECK(call(DistributionChunk, std::move(partial)));
  for (unsigned retry = 0; retry < 2; ++retry) {
    auto large_chunk = authenticated(); large_chunk.Text("r0"); large_chunk.Text("fixtures/large.ats");
    large_chunk.Number(0); large_chunk.Blob(std::span{large}.first(artifact_chunk));
    CHECK(call(DistributionChunk, std::move(large_chunk)));
  }
  auto wrong_retry = authenticated(); wrong_retry.Text("r0"); wrong_retry.Text("images/R0/full.ats"); wrong_retry.Number(0); wrong_retry.Blob(Bytes{'X'});
  CHECK(!call(DistributionChunk, std::move(wrong_retry)));
  auto early = authenticated(); early.Text("r0"); CHECK(!call(DistributionCommit, std::move(early)));
  service.reset();
  service = std::make_unique<Service>(root / "accounts", std::vector<fs::path>{root / "replica"}, root / "bootstrap");
  begin = authenticated(); begin.Text("r0"); begin.Blob(EncodeDistributionFiles(descriptor)); CHECK(call(DistributionBegin, std::move(begin)));
  Reader offsets{response}; CHECK(offsets.Number() == 4 && offsets.Number() == 0 && offsets.Number() == artifact_chunk && offsets.Number() == 1 && offsets.Number() == 0 && offsets.Done());
  CHECK(run("distribution-publish", {"r0", local.string()}) == 0);
  Bytes resumed_large; CHECK(update_lab::ReadFile(store / "fixtures/large.ats", resumed_large) && resumed_large == large);
  CHECK(!fs::exists(store / "catalog.bin")); // Publication alone is invisible to provider clients.
  CHECK(run("distribution-select", {"stable", "none", "r0"}) == 0);
  auto approved_auth = [&] { return prefix("approved", approved); };
  auto approved_call = [&](unsigned kind, Writer data) {
    auto frame = invoke(owner_uid, kind, std::move(data)); response = std::move(frame.payload);
    return frame.kind == Reply;
  };
  CHECK(DistributionCli("distribution-publish", {"r0", local.string()}, approved_auth, approved_call, response) == 0);
  CHECK(DistributionCli("distribution-select", {"stable", "none", "r0"}, approved_auth, approved_call, response) == 0);
  Bytes approved_bytes;
  CHECK(update_lab::ReadFile(root / "distribution/apps/app-approved/catalog.bin", approved_bytes) && approved_bytes == old_catalog);
  CHECK(run("distribution-select", {"stable", "none", "r0"}) == 1); // Stale CAS.
  auto latest = update_lab::Serve(root / "distribution", {update_lab::kDeliveryProtocol, update_lab::ResolveUpdate,
      "apps/shared-editor/resolve-update", 0, update_lab::Encode(update_lab::ResolveRequest{
        "linux-x64", update_lab::kLatest, update_lab::kLatest, {update_lab::kLatest, "en"}, {}, {}}), 1});
  update_lab::UpdatePlan plan;
  CHECK(latest.kind == update_lab::UpdateResolved && update_lab::Decode(latest.payload, plan) && plan.intent.release == 0);
  auto chunk = update_lab::Serve(root / "distribution", {update_lab::kDeliveryProtocol, update_lab::RequestChunk,
      "apps/shared-editor/supply/0", 0, {}, 2});
  CHECK(chunk.kind == update_lab::Chunk && chunk.payload == Bytes({'s','u','p'}));
  chunk = update_lab::Serve(root / "distribution", {update_lab::kDeliveryProtocol, update_lab::RequestChunk,
      "apps/shared-editor/fixture/large", 1, {}, 5});
  CHECK(chunk.kind == update_lab::Chunk && chunk.payload == Bytes(large.begin() + update_lab::kChunkSize, large.end()));
  CHECK(update_lab::Serve(root / "distribution", {update_lab::kDeliveryProtocol, update_lab::RequestChunk,
      "apps/foreign/supply/0", 0, {}, 3}).kind == update_lab::ServiceError);
  // Extend the immutable store. The real CLI uploads, resumes and commits native catalog bytes.
  catalog.platforms["windows-x64"] = {0, 1};
  catalog.components.push_back({"executable/windows-x64/0", 3, "images/R0/windows-x64/update.ats"});
  CHECK(update_lab::AtomicWrite(local / "images/R0/windows-x64/update.ats", Bytes{'w','i','n'}));
  catalog.generation = 1;
  catalog.releases.push_back({1, 0, "supply/1", {{"en", "", 1, 1}}});
  catalog.platforms["linux-x64"].push_back(1); catalog.compatible_executables[1] = {0};
  catalog.components.push_back({"supply/1", 3, "images/R1/full.ats"});
  catalog.components.push_back({"delta/0/1", 3, "images/R1/from-R0.ats"});
  catalog.components.push_back({"delta/1/0", 3, "images/R0/from-R1.ats"});
  CHECK(update_lab::AtomicWrite(local / "images/R1/full.ats", Bytes{'n','e','w'}));
  CHECK(update_lab::AtomicWrite(local / "images/R1/from-R0.ats", Bytes{'u','p','d'}));
  CHECK(update_lab::AtomicWrite(local / "images/R0/from-R1.ats", Bytes{'r','e','v'}));
  CHECK(update_lab::AtomicWrite(local / "catalog.bin", update_lab::Encode(catalog)));
  CHECK(run("distribution-publish", {"r1", local.string()}) == 0);
  CHECK(run("distribution-publish", {"r1", local.string()}) == 0); // Lost commit receipt.
  CHECK(run("distribution-select", {"beta", "none", "r1"}) == 0);
  Bytes stable; CHECK(update_lab::ReadFile(store / "catalog.bin", stable) && stable == old_catalog);
  CHECK(run("distribution-select", {"stable", "r0", "r1"}) == 0);
  CHECK(run("distribution-rollback", {"stable", "r1", "r0"}) == 0);
  CHECK(run("distribution-manifest", {"stable", (root / "selected-catalog.bin").string()}) == 0);
  update_lab::Catalog selected; CHECK(update_lab::ReadFile(root / "selected-catalog.bin", stable) && update_lab::ReadCatalog(stable, selected));
  CHECK(update_lab::FindRelease(selected, 1) && selected.platforms.at("linux-x64") == std::vector<unsigned>{0});
  latest = update_lab::Serve(root / "distribution", {update_lab::kDeliveryProtocol, update_lab::ResolveUpdate,
      "apps/shared-editor/resolve-update", 0, update_lab::Encode(update_lab::ResolveRequest{
        "linux-x64", 1, 0, {update_lab::kLatest, "en"}, {}, {}}), 4});
  CHECK(latest.kind == update_lab::UpdateResolved && update_lab::Decode(latest.payload, plan) &&
        plan.intent.release == 0 && plan.supply.steps == std::vector<std::string>{"delta/1/0"});
  auto viewer_write = prefix("shared-editor", viewer); viewer_write.Text("stable"); viewer_write.Text("r0"); viewer_write.Text("r1");
  CHECK(invoke(viewer_uid, DistributionSelect, std::move(viewer_write)).kind == Error);
  auto viewer_read = prefix("shared-editor", viewer); viewer_read.Text("stable");
  CHECK(invoke(viewer_uid, DistributionManifest, std::move(viewer_read)).kind == Reply);
  auto cross_app = prefix("foreign", owner); cross_app.Text("stable");
  CHECK(invoke(owner_uid, DistributionManifest, std::move(cross_app)).kind == Error);
  auto wrong_endpoint = prefix("shared-editor", developer); wrong_endpoint.Text("stable");
  CHECK(invoke(viewer_uid, DistributionManifest, std::move(wrong_endpoint)).kind == Error);
  auto other = prefix("foreign", foreign); other.Text("stable");
  auto frame = invoke(owner_uid, DistributionManifest, std::move(other)); CHECK(frame.kind == Error);
  CHECK(!fs::exists(root / "distribution/apps/app-foreign"));
  auto claimed = prefix("update-lab", claimed_lab); claimed.Text("stable");
  CHECK(invoke(owner_uid, DistributionManifest, std::move(claimed)).kind == Error);
  Bytes legacy;
  CHECK(update_lab::ReadFile(root / "distribution/apps/app-update-lab/catalog.bin", legacy) && legacy == Bytes({'o','l','d'}));
  // Traversal and final-file symlink escape are rejected before publication writes.
  descriptor[2].path = "images/../escape";
  auto traversal = authenticated(); traversal.Text("evil"); traversal.Blob(EncodeDistributionFiles(descriptor));
  CHECK(!call(DistributionBegin, std::move(traversal)));
  fs::create_directories(root / "outside");
  fs::create_directory_symlink(root / "outside", store / "images/escape");
  descriptor[2].path = "images/escape/file";
  traversal = authenticated(); traversal.Text("evil"); traversal.Blob(EncodeDistributionFiles(descriptor));
  CHECK(call(DistributionBegin, std::move(traversal))); // The staging path itself is safe.
  CHECK(!fs::exists(root / "outside/file"));
  CHECK(!DistributionPath("images/x\\y") && !DistributionPath("images//x") && !DistributionPath("images/.private"));
  // Cross-platform inventory and old image bytes cannot be overwritten or omitted.
  catalog.generation = 2;
  catalog.releases.push_back({2, 0, "supply/2", {{"en", "", 1, 2}}});
  catalog.platforms["linux-x64"].push_back(2); catalog.compatible_executables[2] = {0};
  catalog.components.push_back({"supply/2", 3, "images/R2/full.ats"});
  CHECK(update_lab::AtomicWrite(local / "catalog.bin", update_lab::Encode(catalog)));
  CHECK(update_lab::AtomicWrite(local / "images/R2/full.ats", Bytes{'n','e','w'}));
  auto omitted = catalog; omitted.platforms.erase("windows-x64");
  CHECK(update_lab::AtomicWrite(local / "catalog.bin", update_lab::Encode(omitted)));
  CHECK(run("distribution-publish", {"omission", local.string()}) == 1);
  CHECK(!fs::exists(store / "publications/omission/catalog.bin"));
  CHECK(update_lab::AtomicWrite(local / "catalog.bin", update_lab::Encode(catalog)));
  CHECK(update_lab::AtomicWrite(local / "images/R0/full.ats", Bytes{'B','A','D'}));
  CHECK(run("distribution-publish", {"collision", local.string()}) == 1);
  CHECK(!fs::exists(store / "publications/collision/catalog.bin"));
  CHECK(update_lab::ReadFile(store / "images/R0/full.ats", stable) && stable == Bytes({'s','u','p'}));
  CHECK(update_lab::AtomicWrite(local / "images/R0/full.ats", Bytes{'s','u','p'}));
  fs::create_directory_symlink(root / "outside", store / "images/R2");
  CHECK(run("distribution-publish", {"escape", local.string()}) == 1);
  CHECK(!fs::exists(root / "outside/full.ats") && !fs::exists(store / "publications/escape/catalog.bin"));
  {
    update_lab::FileLock competing{store / "publisher.lock"}; CHECK(competing.acquired());
    CHECK(run("distribution-manifest", {"stable"}) == 1);
  }
  Writer synthetic; synthetic.Text("stable"); Reader synthetic_request{synthetic.bytes};
  CHECK(!HandleDistributionCommand(DistributionManifest, "shared-editor", "test", owner_uid, "owner", synthetic_request, root / "distribution").ok);
  auto demote = prefix("shared-editor", owner); demote.Text("developer@example.test"); demote.Text("viewer");
  CHECK(invoke(owner_uid, Grant, std::move(demote)).kind == Reply);
  auto after_demote = authenticated(); after_demote.Text("r1");
  CHECK(!call(DistributionCommit, std::move(after_demote)));
  // Reopen with the identical account/session and channel state.
  service.reset(); service = std::make_unique<Service>(root / "accounts", std::vector<fs::path>{root / "replica"}, root / "bootstrap");
  CHECK(run("distribution-manifest", {"stable"}) == 0);
  std::map<std::string, DistributionProvision> configured; std::string config_error;
  CHECK(ReadDistributionProvisioning(root / "distribution-apps.conf", configured, config_error) && configured.size() == 3);
  CHECK(DistributionWorkspaceMatches(root / "accounts", "shared-editor", "owner@example.test"));
  CHECK(!DistributionWorkspaceMatches(root / "accounts", "shared-editor", "viewer@example.test"));
  std::ofstream(root / "bad-apps.conf") << "foreign=owner@example.test|" << (root / "distribution/apps/app-shared-editor").string() << '\n';
  CHECK(!ReadDistributionProvisioning(root / "bad-apps.conf", configured, config_error));
  fs::create_directory_symlink(root / "distribution/apps/app-approved", root / "app-symlink");
  std::ofstream(root / "symlink-apps.conf") << "symlink=owner@example.test|" << (root / "app-symlink").string() << '\n';
  CHECK(!ReadDistributionProvisioning(root / "symlink-apps.conf", configured, config_error));
  fs::permissions(root / "bad-apps.conf", fs::perms::group_write, fs::perm_options::add);
  CHECK(!ReadDistributionProvisioning(root / "bad-apps.conf", configured, config_error));
  CHECK((fs::status(store / "catalog.bin").permissions() & fs::perms::group_read) != fs::perms::none);
  CHECK((fs::status(store / "images/R0/full.ats").permissions() & fs::perms::group_read) != fs::perms::none);
  CHECK((fs::status(store / "publication-uploads" / developer_uid / "r0" / "owner").permissions() & fs::perms::group_read) == fs::perms::none);
  std::cout << "Fixture: " << root.string() << '\n';
  std::cout << "DISTRIBUTION_RPC_PASS: actual auth, durable resume, native provider, channels, rollback, isolation, immutability\n";
}
