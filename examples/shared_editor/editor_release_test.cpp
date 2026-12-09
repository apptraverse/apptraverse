#include "editor_update.h"
#include "editor_model.h"
#include "../update_lab/state_package.h"
#include <cstdlib>
#include <iostream>
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/distilled_domain_export.h"

using namespace apptraverse;
using namespace apptraverse::example::shared_editor;
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " #x " line " << __LINE__ << '\n'; std::abort(); } } while (false)
int main(int argc, char** argv) {
  if (argc == 4 && std::string{argv[1]} == "--inspect-deployment") {
    EnsureEditorReleaseRegistration();
    update_lab::Bytes bytes; ae::RamDomainStorage storage; unsigned revision{};
    CHECK(update_lab::ReadFile(argv[2], bytes));
    CHECK(update_lab::ApplyStatePackage(bytes, storage, revision));
    ae::Domain domain{storage};
    auto definition = ReleaseDefinition::ptr::Declare(ae::CreateWith{domain}.with_id(kEditorReleaseId)).Load();
    CHECK(definition && definition->deployment.is_valid());
    CHECK(definition->deployment.Load()->registration_parent_uid == argv[3]);
    std::cout << "PASS published native deployment registration parent\n"; return 0;
  }
  if (argc == 4 && std::string{argv[1]} == "--inspect-deployment") {
    EnsureEditorReleaseRegistration();
    update_lab::Bytes bytes; ae::RamDomainStorage storage; unsigned revision{};
    CHECK(update_lab::ReadFile(argv[2], bytes) && update_lab::ApplyStatePackage(bytes, storage, revision));
    ae::Domain domain{storage};
    auto definition = ReleaseDefinition::ptr::Declare(ae::CreateWith{domain}.with_id(kEditorReleaseId)).Load();
    CHECK(definition && definition->deployment.is_valid());
    CHECK(definition->deployment.Load()->registration_parent_uid == argv[3]);
    std::cout << "PASS published native deployment registration parent\n"; return 0;
  }
  if (argc != 2 && argc != 3) return 2;
  EnsureEditorReleaseRegistration(); EnsureEditorRegistration();
  std::vector<ae::RamDomainStorage> supplies;
  for (unsigned i = 0; i < 3; ++i) {
    supplies.push_back(BuildEditorRelease(i, argv[1]));
    CHECK(supplies.back().state.contains(kEditorReleaseId));
    ae::Domain domain{supplies.back()};
    auto definition = ReleaseDefinition::ptr::Declare(ae::CreateWith{domain}.with_id(kEditorReleaseId)).Load();
    CHECK(definition->release == i && definition->executable == (i == 2 ? 1 : 0));
    CHECK(definition->deployment.is_valid());
    CHECK(definition->deployment.Load()->registration_parent_uid == "3ac93165-3d37-4970-87a6-fa4ee27744e4");
    CHECK(definition->deployment.is_valid());
    CHECK(definition->deployment.Load()->registration_parent_uid == "3ac93165-3d37-4970-87a6-fa4ee27744e4");
    CHECK(definition->locales.size() == (i == 0 ? 2 : 3));
    CHECK(definition->app_icon.is_valid() && !definition->app_icon.Load()->png.empty());
    CHECK(definition->image_control.is_valid() == (i == 2));
    if (i == 2) {
      auto control = definition->image_control.Load();
      CHECK(control->image.id() == definition->app_icon.id());
      CHECK(control->image.Load()->revision == 1);
    }
  }
  {
    auto backing = supplies[0]; ae::Domain domain{backing};
    auto deployment = ReleaseDeployment::ptr::Declare(ae::CreateWith{domain}.with_id(kEditorDeploymentId)).Load();
    CHECK(deployment && deployment->push_uid.empty());
    std::string parent = "10000000-0000-0000-0000-000000000001", push = "10000000-0000-0000-0000-000000000002";
    auto configured = BuildEditorRelease(0, argv[1], parent, push);
    std::vector<std::uint8_t> bytes; CHECK(SerializeNativeStorage(configured, bytes));
    ReleaseDefinition::ptr definition;
    CHECK(AdoptEditorReleaseSupply(backing, domain, bytes, definition));
    CHECK(deployment->registration_parent_uid == parent && deployment->push_uid == push);
    CHECK(definition->deployment.Load().get() == deployment.get());
  }
  for (unsigned from = 0; from < 3; ++from) for (unsigned to = 0; to < 3; ++to) {
    if (from + 1 != to && to + 1 != from) continue;
    auto materialized = supplies[from]; unsigned revision = from;
    auto delta = update_lab::DeltaState(supplies[from], supplies[to], from, to);
    CHECK(!delta.empty());
    CHECK(update_lab::ApplyStatePackage(delta, materialized, revision) && revision == to);
    CHECK(materialized.state == supplies[to].state);
    CHECK(materialized.object_scopes == supplies[to].object_scopes);
  }
  auto russian = BuildEditorLocale("ru"), german = BuildEditorLocale("de");
  CHECK(russian.state.contains(EditorLocaleId("ru")) && german.state.contains(EditorLocaleId("de")));
  {
    auto old_ru = BuildEditorLocale("ru", 1), new_ru = BuildEditorLocale("ru", 2);
    auto changed = old_ru; unsigned revision = 0;
    CHECK(update_lab::ApplyStatePackage(update_lab::DeltaState(old_ru, new_ru, 0, 2), changed, revision) && revision == 2);
    CHECK(changed.state == new_ru.state && old_ru.state != new_ru.state);
    CHECK(update_lab::ApplyStatePackage(update_lab::DeltaState(new_ru, old_ru, 2, 0), changed, revision) && revision == 0);
    CHECK(changed.state == old_ru.state);
    update_lab::Catalog catalog{update_lab::kCatalogFormat, 2, {}, {}, {{update_lab::Platform(), {0,1,2}}}, {}};
    for (unsigned i = 0; i < 3; ++i) catalog.releases.push_back({i, i == 2 ? 1U : 0U, "supply/" + std::to_string(i),
        {{"en", "", EditorLocaleId("en").id(), 0}, {"ru", update_lab::LanguageId(i == 2 ? 2 : 0, "ru"), EditorLocaleId("ru").id(), i == 2 ? 2U : 0U},
         {"de", update_lab::LanguageId(1, "de"), EditorLocaleId("de").id(), 1}}});
    for (auto id : {update_lab::DeltaId(1,2), update_lab::DeltaId(2,1), update_lab::DeltaId(0,2,"ru"), update_lab::DeltaId(2,0,"ru")})
      catalog.components.push_back({id, 1, id});
    update_lab::ResolveRequest request{}; request.platform = update_lab::Platform(); request.current = 1; request.executable = 1;
    request.target = {2, "en"}; request.installed = {{"en",0},{"ru",0}};
    update_lab::UpdatePlan plan;
    CHECK(update_lab::Resolve(catalog, request, plan).empty());
    CHECK(plan.resources.size() == 1 && plan.resources[0].steps == std::vector<std::string>{update_lab::DeltaId(0,2,"ru")});
    request.installed = {{"en",0}};
    CHECK(update_lab::Resolve(catalog, request, plan).empty() && plan.resources.empty());
    request.current = 2; request.executable = 0; request.target = {1,"en"}; request.installed = {{"en",0},{"ru",2}};
    CHECK(update_lab::Resolve(catalog, request, plan).empty());
    CHECK(plan.resources.size() == 1 && plan.resources[0].steps == std::vector<std::string>{update_lab::DeltaId(2,0,"ru")});
    std::cout << "PASS changed RU native forward/reverse resource delta, installed-only optional planner\n";
  }
  ae::RamDomainStorage user;
  ae::ObjId document_id, original_edit;
  std::vector<AtomId> original_ids;
  {
    auto backing = supplies[0];
    OverlayDomainStorage overlay{user, backing, CollectStoredObjectIds(backing)};
    ae::Domain domain{overlay};
    auto document = CreateDocument(domain);
    auto event = ReplaceEvent::ptr::Create(ae::CreateWith{domain});
    CHECK(document->PrepareReplace(*event, 0, 0, "Hello \xf0\x9f\x8c\x8d", "owner"));
    original_edit = event.id(); document->Commit(event);
    document_id = document.id(); original_ids = document->VisibleIds();
    document.Save();
  }
  std::vector<std::uint8_t> before;
  CHECK(SerializeUserStorage(user, before));
  for (unsigned i = 1; i < 3; ++i) {
    auto backing = supplies[i];
    OverlayDomainStorage overlay{user, backing, CollectStoredObjectIds(backing)};
    ae::Domain domain{overlay};
    auto document = Document::ptr::Declare(ae::CreateWith{domain}.with_id(document_id));
    auto loaded = document.Load();
    CHECK(loaded);
    CHECK(document->TextUtf8() == "Hello \xf0\x9f\x8c\x8d");
    CHECK(document->VisibleIds() == original_ids && document->EditEnabled(original_edit));
    document.Save();
    std::vector<std::uint8_t> after;
    CHECK(SerializeUserStorage(user, after) && before == after);
  }
  if (argc == 3) {
    ae::RamDomainStorage legacy_user;
    CHECK(LoadUserStorageFile(legacy_user, std::filesystem::path{argv[2]}));
    constexpr ae::ObjId clone_id{0x7e203100};
    CHECK(legacy_user.Load({clone_id, ReleaseControlPrefab::kClassId, 0}).result == ae::DomainLoadResult::kLoaded);
    CHECK(legacy_user.Load({clone_id, ReleaseControlPrefab::kClassId, 1}).result != ae::DomainLoadResult::kLoaded);
    auto backing = supplies[0];
    OverlayDomainStorage overlay{legacy_user, backing, CollectStoredObjectIds(backing)};
    ae::Domain domain{overlay};
    auto clone = ReleaseControlPrefab::ptr::Declare(ae::CreateWith{domain}.with_id(clone_id));
    auto loaded_clone = clone.Load();
    CHECK(loaded_clone && clone->origin_id() == kEditorControlPrefabId && clone->label == "USER override" && clone->badge.empty());
    ReleaseDefinition::ptr definition;
    for (unsigned revision : {1U, 2U, 1U, 2U}) {
      std::vector<std::uint8_t> bytes; CHECK(SerializeNativeStorage(supplies[revision], bytes));
      CHECK(AdoptEditorReleaseSupply(backing, domain, bytes, definition));
      CHECK(UpgradeEditorControlClone(domain, *clone));
      CHECK(clone->label == "USER override");
      CHECK(clone->badge == (revision == 2 ? "S1 / R2" : ""));
      clone.Save();
      CHECK(legacy_user.Load({clone_id, ReleaseControlPrefab::kClassId, 1}).result != ae::DomainLoadResult::kLoaded);
    }
    clone->badge = "USER S1 override"; clone->owns_badge = true; clone.Save();
    CHECK(legacy_user.Load({clone_id, ReleaseControlPrefab::kClassId, 1}).result == ae::DomainLoadResult::kLoaded);
    std::vector<std::uint8_t> bytes; CHECK(SerializeNativeStorage(supplies[1], bytes));
    CHECK(AdoptEditorReleaseSupply(backing, domain, bytes, definition) && UpgradeEditorControlClone(domain, *clone));
    CHECK(clone->label == "USER override" && clone->badge == "USER S1 override");
    std::cout << "PASS actual S0 prefab clone to R2 S1, origin/inherited layer/USER S0+S1 overrides/rollback\n";
  }
  std::cout << "PASS R0/E0, R1/E0 locales, R2/E1 linked image; full adjacent forward/reverse native deltas; cold USER S0 text/Unicode/IDs/undo unchanged\n";
}
