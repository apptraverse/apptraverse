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
  if (argc != 2) return 2;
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
    CHECK(definition->locales.size() == (i == 0 ? 2 : 3));
    CHECK(definition->app_icon.is_valid() && !definition->app_icon.Load()->png.empty());
    CHECK(definition->image_control.is_valid() == (i == 2));
    if (i == 2) {
      auto control = definition->image_control.Load();
      CHECK(control->image.id() == definition->app_icon.id());
      CHECK(control->image.Load()->revision == 1);
    }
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
  std::cout << "PASS R0/E0, R1/E0 locales, R2/E1 linked image; full adjacent forward/reverse native deltas; cold USER S0 text/Unicode/IDs/undo unchanged\n";
}
