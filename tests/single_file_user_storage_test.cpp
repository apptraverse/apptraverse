#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include "apptraverse/managed_state_tree.h"
#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/overlay_domain_storage.h"
#include "../src/object_storage_config.h"

#define CHECK(x) do { if (!(x)) { std::cerr << "CHECK " #x << " line " << __LINE__ << '\n'; std::exit(1); } } while(false)

namespace {
std::vector<std::uint8_t> ReadBytes(std::filesystem::path const& file) {
  std::ifstream input{file, std::ios::binary};
  CHECK(input);
  std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>{input}, {}};
  CHECK(!input.bad());
  return bytes;
}

void CheckSnapshot(ae::RamDomainStorage& user, ae::ObjectData const& value) {
  ae::ObjId const object{101}, removed{102};
  CHECK(user.state.at(object)->at(301).at(0) == value);
  CHECK(user.state.at(object)->at(301).at(7) == ae::ObjectData({8, 9}));
  CHECK(user.ReadObjectScope(object) ==
        (ae::ObjectScope{object, ae::ObjId{99}, true}));
  CHECK(user.IsConstantObject(object));
  CHECK(user.ReadObjectScope(ae::ObjId{103}) == ae::ObjectScope{});
  CHECK(!user.ReadObjectScope(ae::ObjId{104}).has_value());
  ae::RamDomainStorage backing;
  backing.SaveData(ae::DomainQuery{removed, 1, 0}, {4});
  apptraverse::OverlayDomainStorage overlay{user, backing};
  CHECK(overlay.Load(ae::DomainQuery{removed, 1, 0}).result ==
        ae::DomainLoadResult::kRemoved);
}

void CheckNumberedSnapshots(std::filesystem::path const& profile) {
  using apptraverse::LoadUserStorageFile;
  using apptraverse::LoadUserStorageSnapshot;
  using apptraverse::SaveUserStorageFile;
  using apptraverse::SaveUserStorageSnapshot;

  ae::ObjId const object{201}, removed{202};
  ae::DomainQuery const changed{object, 401, 0};
  ae::DomainQuery const unchanged_version{object, 401, 1};
  ae::DomainQuery const unchanged_class{object, 402, 0};
  ae::DomainQuery const removed_query{removed, 403, 0};
  ae::ObjectData large_layer(16 * 1024, 0);
  std::uint32_t random = 7;
  for (auto& byte : large_layer) {
    random = random * 1664525u + 1013904223u;
    byte = static_cast<std::uint8_t>(random >> 24);
  }
  ae::RamDomainStorage legacy;
  legacy.SaveData(changed, {1});
  legacy.SaveData(unchanged_version, ae::ObjectData{large_layer});
  legacy.SaveData(unchanged_class, ae::ObjectData{large_layer});
  legacy.SaveData(removed_query, {8});
  legacy.object_scopes[object] = {object, ae::ObjId{200}, true};
  CHECK(SaveUserStorageFile(legacy, profile));

  auto const local_profile = profile / "local";
  ae::RamDomainStorage local;
  local.SaveData(changed, {90});
  CHECK(SaveUserStorageFile(local, local_profile));
  auto const local_bytes = ReadBytes(local_profile / "user.bin");

  ae::RamDomainStorage user;
  CHECK(LoadUserStorageSnapshot(user, profile));
  CHECK(user.state == legacy.state);
  CHECK(user.object_scopes == legacy.object_scopes);
  CHECK(SaveUserStorageSnapshot(user, profile, 0));
  auto const zero = profile / "user0.bin";
  auto const one = profile / "user1.bin";
  auto const two = profile / "user2.bin";
  auto const zero_bytes = ReadBytes(zero);

  user.SaveData(changed, {2});
  CHECK(SaveUserStorageSnapshot(user, profile, 1));
  auto const one_bytes = ReadBytes(one);
  // Only one small layer changed. Even the other layers of that same object
  // are inherited, so this archive is far smaller than the full snapshot.
  CHECK(one_bytes.size() < zero_bytes.size() / 4);
  ae::RamDomainStorage at_one;
  CHECK(LoadUserStorageSnapshot(at_one, profile, 1));
  CHECK(at_one.state == user.state);
  CHECK(at_one.object_scopes == user.object_scopes);

  user.state.at(object)->at(401).erase(1);
  user.state.at(object)->erase(402);
  user.Remove(removed);
  user.object_scopes.erase(object);
  CHECK(!SaveUserStorageSnapshot(user, profile, 0));
  CHECK(!SaveUserStorageSnapshot(user, profile, 3));
  CHECK(SaveUserStorageSnapshot(user, profile, 2));
  CHECK(ReadBytes(zero) == zero_bytes);
  CHECK(ReadBytes(one) == one_bytes);

  ae::RamDomainStorage at_zero;
  CHECK(LoadUserStorageSnapshot(at_zero, profile, 0));
  CHECK(at_zero.state == legacy.state);
  CHECK(at_zero.object_scopes == legacy.object_scopes);
  CHECK(LoadUserStorageSnapshot(at_one, profile, 1));
  CHECK(at_one.state.at(object)->at(401).at(0) == ae::ObjectData({2}));
  CHECK(at_one.state.at(object)->at(401).at(1) == large_layer);
  CHECK(at_one.state.at(object)->at(402).at(0) == large_layer);

  ae::RamDomainStorage cold;
  CHECK(LoadUserStorageSnapshot(cold, profile));
  CHECK(cold.state == user.state);
  CHECK(cold.object_scopes == user.object_scopes);
  ae::RamDomainStorage backing;
  backing.SaveData(removed_query, {99});
  apptraverse::OverlayDomainStorage overlay{cold, backing};
  CHECK(overlay.Load(removed_query).result == ae::DomainLoadResult::kRemoved);

  user.SaveData(changed, {3});
  CHECK(SaveUserStorageSnapshot(user, profile, 2));
  auto const two_bytes = ReadBytes(two);
  std::filesystem::last_write_time(
      two, std::filesystem::last_write_time(two) - std::chrono::hours{24});
  auto const unchanged_timestamp = std::filesystem::last_write_time(two);
  CHECK(SaveUserStorageSnapshot(user, profile, 2));
  CHECK(ReadBytes(two) == two_bytes);
  CHECK(std::filesystem::last_write_time(two) == unchanged_timestamp);
  CHECK(ReadBytes(zero) == zero_bytes);
  CHECK(ReadBytes(one) == one_bytes);

  {
    std::ofstream pending{profile / "user3.bin.pending", std::ios::binary};
    CHECK(pending.put('\xff'));
  }
  CHECK(LoadUserStorageSnapshot(cold, profile));
  CHECK(cold.state == user.state);
  CHECK(cold.object_scopes == user.object_scopes);

  ae::ObjId const unsaved{299};
  cold.SaveData(ae::DomainQuery{unsaved, 499, 0}, {37});
  cold.object_scopes[unsaved] = {unsaved, ae::ObjId{298}, false};
  auto const state_before_failure = cold.state;
  auto const scopes_before_failure = cold.object_scopes;
  CHECK(!LoadUserStorageSnapshot(cold, profile, 3));
  CHECK(cold.state == state_before_failure);
  CHECK(cold.object_scopes == scopes_before_failure);

  auto const pending = profile / "user1.bin.pending";
  std::filesystem::rename(one, pending);
  CHECK(!LoadUserStorageSnapshot(cold, profile));
  CHECK(cold.state == state_before_failure);
  CHECK(cold.object_scopes == scopes_before_failure);
  {
    std::ofstream broken{one, std::ios::binary};
    CHECK(broken.put('\xff'));
  }
  CHECK(!LoadUserStorageSnapshot(cold, profile));
  CHECK(cold.state == state_before_failure);
  CHECK(cold.object_scopes == scopes_before_failure);
  CHECK(std::filesystem::remove(one));
  std::filesystem::rename(pending, one);
  CHECK(ReadBytes(one) == one_bytes);
  CHECK(ReadBytes(local_profile / "user.bin") == local_bytes);
  ae::RamDomainStorage local_again;
  CHECK(LoadUserStorageFile(local_again, local_profile));
  CHECK(local_again.state == local.state);

  // Revive a removed identity with only its new class. Older layers stay retired.
  user.SaveData({removed, 404, 0}, {});
  for (std::uint8_t generation = 3; generation <= 10; ++generation) {
    user.SaveData(changed, {generation});
    CHECK(SaveUserStorageSnapshot(user, profile, generation));
  }
  CHECK(LoadUserStorageSnapshot(cold, profile));
  CHECK(cold.state == user.state);
  CHECK(cold.state.at(object)->at(401).at(0) == ae::ObjectData({10}));
  CHECK(!cold.state.at(removed)->contains(403));
  CHECK(cold.state.at(removed)->at(404).at(0).empty());
}

void CheckStateSnapshotTree(std::filesystem::path const& profile) {
  using apptraverse::ListStateSnapshots;
  using apptraverse::LoadStateSnapshot;
  using apptraverse::SaveStateSnapshot;
  using apptraverse::SaveStateSnapshotBounded;
  using apptraverse::SaveUserStorageFile;
  using apptraverse::StateSnapshotInfo;

  ae::DomainQuery const shared_key{ae::ObjId{301}, 501, 0};
  ae::DomainQuery const inherited{shared_key.id, shared_key.class_id, 1};
  ae::DomainQuery const removed{ae::ObjId{302}, 502, 0};
  ae::ObjectData large_layer(32 * 1024);
  std::uint32_t random = 13;
  for (auto& byte : large_layer) {
    random = random * 1664525u + 1013904223u;
    byte = static_cast<std::uint8_t>(random >> 24);
  }
  ae::RamDomainStorage user;
  ae::RamDomainStorage local;
  user.SaveData(shared_key, {1});
  local.SaveData(shared_key, {9});
  user.SaveData(inherited, ae::ObjectData{large_layer});
  local.SaveData(inherited, ae::ObjectData{large_layer});
  user.SaveData(removed, {2});
  local.SaveData(removed, {8});
  local.object_scopes[shared_key.id] = {shared_key.id, ae::ObjId{300}, false};
  CHECK(SaveUserStorageFile(user, profile));
  CHECK(SaveUserStorageFile(local, profile / "local"));
  auto const legacy_user = ReadBytes(profile / "user.bin");
  auto const legacy_local = ReadBytes(profile / "local" / "user.bin");

  auto const history = profile / "local" / "snapshots";
  StateSnapshotInfo bounded{42, 1, 100};
  CHECK(!SaveStateSnapshotBounded(user, local, profile, std::nullopt, 1, bounded));
  CHECK(bounded.id == 42 && bounded.parent == 1 && bounded.bytes == 100);
  CHECK(!std::filesystem::exists(history));

  using apptraverse::managed::DeserializeStatePair;
  using apptraverse::managed::SerializeStatePair;
  std::vector<std::uint8_t> envelope, repeated;
  CHECK(SerializeStatePair(user, local, envelope));
  ae::RamDomainStorage decoded_user, decoded_local;
  CHECK(DeserializeStatePair(decoded_user, decoded_local, envelope));
  CHECK(SerializeStatePair(decoded_user, decoded_local, repeated));
  CHECK(repeated == envelope);
  auto damaged = envelope;
  damaged.push_back(0);
  CHECK(!DeserializeStatePair(decoded_user, decoded_local, damaged));
  CHECK(!DeserializeStatePair(decoded_user, decoded_user, envelope));
  CHECK(SerializeStatePair(decoded_user, decoded_local, repeated));
  CHECK(repeated == envelope);

  std::uint64_t root{}, left{}, leaf{}, right{};
  CHECK(SaveStateSnapshot(user, local, profile, std::nullopt, root));
  CHECK(root == 0);
  auto const root_bytes = ReadBytes(history / "snapshot0.bin");

  user.SaveData(shared_key, {3});
  local.Remove(removed.id);
  local.object_scopes.erase(shared_key.id);
  CHECK(SaveStateSnapshotBounded(user, local, profile, root, root_bytes.size(), bounded));
  left = bounded.id;
  CHECK(left == 1);
  auto const left_bytes = ReadBytes(history / "snapshot1.bin");
  CHECK(bounded.parent == root && bounded.bytes == left_bytes.size());
  CHECK(left_bytes.size() < root_bytes.size() / 4);
  auto const left_user = user.state;
  auto const left_local = local.state;

  local.SaveData(shared_key, {4});
  CHECK(SaveStateSnapshot(user, local, profile, left, leaf));
  CHECK(leaf == 2);
  auto const leaf_local = local.state;

  CHECK(LoadStateSnapshot(user, local, profile, root));
  CHECK(user.state.at(shared_key.id)->at(shared_key.class_id).at(0) ==
        ae::ObjectData({1}));
  CHECK(local.state.at(shared_key.id)->at(shared_key.class_id).at(0) ==
        ae::ObjectData({9}));
  CHECK(local.ReadObjectScope(shared_key.id) ==
        (ae::ObjectScope{shared_key.id, ae::ObjId{300}, false}));
  user.Remove(removed.id);
  local.SaveData(shared_key, {5});
  CHECK(SaveStateSnapshot(user, local, profile, root, right));
  CHECK(right == 3);
  auto const right_user = user.state;
  auto const right_local = local.state;
  CHECK(ReadBytes(history / "snapshot0.bin") == root_bytes);
  CHECK(ReadBytes(history / "snapshot1.bin") == left_bytes);

  {
    std::ofstream pending{history / "snapshot4.bin.pending", std::ios::binary};
    CHECK(pending.put('\xff'));
  }
  std::vector<StateSnapshotInfo> snapshots;
  CHECK(ListStateSnapshots(profile, snapshots));
  CHECK(snapshots.size() == 4);
  CHECK(snapshots[0].id == root && !snapshots[0].parent);
  CHECK(snapshots[1].id == left && snapshots[1].parent == root);
  CHECK(snapshots[2].id == leaf && snapshots[2].parent == left);
  CHECK(snapshots[3].id == right && snapshots[3].parent == root);
  CHECK(snapshots[0].bytes == root_bytes.size());
  CHECK(snapshots[1].bytes == left_bytes.size());

  CHECK(LoadStateSnapshot(user, local, profile, left));
  CHECK(user.state == left_user && local.state == left_local);
  CHECK(!local.ReadObjectScope(shared_key.id));
  CHECK(LoadStateSnapshot(user, local, profile, leaf));
  CHECK(user.state == left_user && local.state == leaf_local);
  CHECK(LoadStateSnapshot(user, local, profile));
  CHECK(user.state == right_user && local.state == right_local);
  CHECK(local.ReadObjectScope(shared_key.id) ==
        (ae::ObjectScope{shared_key.id, ae::ObjId{300}, false}));
  CHECK(ReadBytes(profile / "user.bin") == legacy_user);
  CHECK(ReadBytes(profile / "local" / "user.bin") == legacy_local);

  user.SaveData(shared_key, {6});
  local.SaveData(shared_key, {7});
  auto const untouched_user = user.state;
  auto const untouched_local = local.state;
  auto const untouched_scopes = local.object_scopes;
  CHECK(!LoadStateSnapshot(user, local, profile, 4));
  std::uint64_t invalid_id = 42;
  CHECK(!SaveStateSnapshot(user, local, profile, std::nullopt, invalid_id));
  CHECK(invalid_id == 42);
  CHECK(!SaveStateSnapshot(user, local, profile, 4, invalid_id));
  CHECK(invalid_id == 42);
  {
    std::ofstream invalid{history / "snapshot2.bin",
                          std::ios::binary | std::ios::trunc};
    CHECK(invalid.put('\xff'));
  }
  CHECK(!LoadStateSnapshot(user, local, profile, leaf));
  CHECK(user.state == untouched_user && local.state == untouched_local);
  CHECK(local.object_scopes == untouched_scopes);
  CHECK(LoadStateSnapshot(user, local, profile, right));
  CHECK(user.state == right_user && local.state == right_local);
}
}  // namespace

int main() {
  using apptraverse::DeserializeUserStorage;
  using apptraverse::LoadUserStorageFile;
  using apptraverse::SaveUserStorageFile;
  using apptraverse::SerializeUserStorage;
  auto path = std::filesystem::temp_directory_path() /
      ("single-user-" + std::to_string(ae::ObjId::GenerateUnique().id()));
  ae::ObjId const object{101}, removed{102};
  ae::DomainQuery const q{object, 301, 0};
  ae::ObjectScope const scope{object, ae::ObjId{99}, true};
  {
    ae::RamDomainStorage user; auto const user_profile = path;
    CHECK(apptraverse::LoadUserStorageFile(user, user_profile));
    user.SaveData(q, {1, 2, 3});
    user.SaveData(ae::DomainQuery{object, 301, 7}, {8, 9});
    user.Remove(removed);
    user.object_scopes[object] = scope;
    user.object_scopes[ae::ObjId{103}] = {}; // explicit reset, not missing
    std::vector<std::uint8_t> bytes{0xff, 0xff};
    CHECK(SerializeUserStorage(user, bytes));
    auto const original_bytes = bytes;
    CHECK(SerializeUserStorage(user, bytes));
    CHECK(bytes == original_bytes); // Replace, rather than append to the output.
    ae::RamDomainStorage decoded;
    decoded.SaveData(ae::DomainQuery{ae::ObjId{999}, 1, 0}, {42});
    CHECK(DeserializeUserStorage(decoded, bytes));
    CHECK(!decoded.state.contains(ae::ObjId{999}));
    CheckSnapshot(decoded, {1, 2, 3});
    CHECK(bytes == original_bytes);
    // Both codec directions work without creating a USER directory or file.
    CHECK(!std::filesystem::exists(path));
    CHECK(apptraverse::SaveUserStorageFile(user, user_profile));
    CHECK(ReadBytes(user_profile / "user.bin") == bytes);
    CHECK(std::filesystem::is_regular_file((user_profile / "user.bin")));
    CHECK(std::distance(std::filesystem::directory_iterator(path), {}) == 1);
  }
  {
    ae::RamDomainStorage user; auto const user_profile = path;
    CHECK(apptraverse::LoadUserStorageFile(user, user_profile));
    CheckSnapshot(user, {1, 2, 3});
    ae::RamDomainStorage decoded;
    CHECK(DeserializeUserStorage(decoded, ReadBytes(user_profile / "user.bin")));
    CheckSnapshot(decoded, {1, 2, 3});
    user.SaveData(q, {5, 6});
    // Dirty RAM is invisible to a separate disk reader until explicit SaveFile.
    ae::RamDomainStorage old; auto const old_profile = path;
    CHECK(apptraverse::LoadUserStorageFile(old, old_profile));
    CHECK(old.state.at(object)->at(301).at(0) == ae::ObjectData({1,2,3}));
    CHECK(apptraverse::SaveUserStorageFile(user, user_profile)); // overwrite existing file

    // A byte snapshot can be persisted by a different host and read by FileLoad.
    auto const external_profile = path / "external";
    std::filesystem::create_directory(external_profile);
    std::vector<std::uint8_t> bytes;
    CHECK(SerializeUserStorage(user, bytes));
    {
      std::ofstream output{external_profile / "user.bin", std::ios::binary};
      output.write(reinterpret_cast<char const*>(bytes.data()),
                   static_cast<std::streamsize>(bytes.size()));
      output.close();
      CHECK(output);
    }
    ae::RamDomainStorage external;
    CHECK(LoadUserStorageFile(external, external_profile));
    CheckSnapshot(external, {5, 6});

    // A late metadata failure must not replace previously decoded object data.
    external.SaveData(q, {77});
    external.object_scopes[object] = {object, ae::ObjId{98}, false};
    std::vector<std::uint8_t> before;
    CHECK(SerializeUserStorage(external, before));
    for (std::size_t size = 0; size < bytes.size(); ++size) {
      std::vector<std::uint8_t> truncated{bytes.begin(), bytes.begin() + size};
      CHECK(!DeserializeUserStorage(external, truncated));
      std::vector<std::uint8_t> after;
      CHECK(SerializeUserStorage(external, after));
      CHECK(after == before);
    }
    CHECK(LoadUserStorageFile(external, path / "missing"));
    CHECK(external.state.empty());
    CHECK(external.object_scopes.empty());
  }
  {
    ae::RamDomainStorage user; auto const user_profile = path;
    CHECK(apptraverse::LoadUserStorageFile(user, user_profile));
    CHECK(user.state.at(object)->at(301).at(0) == ae::ObjectData({5,6}));
    user.SaveData(q, {99}); // destruction must not flush
  }
  ae::RamDomainStorage user; auto const user_profile = path;
  CHECK(apptraverse::LoadUserStorageFile(user, user_profile));
  CHECK(user.state.at(object)->at(301).at(0) == ae::ObjectData({5,6}));
  {
    // Include incompressible input and an archive element spanning blocks.
    constexpr std::size_t block_size = 16 * 1024;
    ae::ObjectData data(block_size * 3 + 7, 42);
    std::uint32_t random = 7;
    for (std::size_t i = block_size; i < block_size * 2; ++i) {
      random = random * 1664525u + 1013904223u;
      data[i] = static_cast<std::uint8_t>(random >> 24);
    }
    user.SaveData(q, ae::ObjectData{data});
    auto const local_profile = path / "local";
    CHECK(SaveUserStorageFile(user, local_profile));
    auto const packed = ReadBytes(local_profile / "user.bin");
    std::vector<std::uint8_t> native;
    CHECK(apptraverse::SerializeNativeStorage(user, native));
    if constexpr (apptraverse::storage_compression::kCompressSnapshots) {
      CHECK(packed.size() < native.size());
      CHECK(packed[0] == 0 && packed[1] == 64);
      ae::RamDomainStorage wrong_format;
      CHECK(!DeserializeUserStorage(wrong_format, native));
    } else {
      CHECK(packed == native);
    }
    ae::RamDomainStorage decoded;
    CHECK(LoadUserStorageFile(decoded, local_profile));
    CheckSnapshot(decoded, data);
    auto truncated = packed;
    truncated.pop_back();
    CHECK(!DeserializeUserStorage(decoded, truncated));
    CheckSnapshot(decoded, data);
  }
  CheckNumberedSnapshots(path / "numbered");
  CheckStateSnapshotTree(path / "paired");
  std::filesystem::remove_all(path);
  std::cout << "SINGLE_FILE_USER_STORAGE_OK\n";
}
