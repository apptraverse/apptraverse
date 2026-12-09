// Frozen producer executable: the application prefab is genuinely S0-only.
#include "apptraverse/object_macros.h"
#include "apptraverse/object_clone.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/single_file_user_storage.h"
#include <iostream>
using namespace apptraverse;
class LegacyEditorPrefab : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::ReleaseControlPrefab", LegacyEditorPrefab, ae::Obj, 0)
 protected: LegacyEditorPrefab() = default;
 public:
  explicit LegacyEditorPrefab(ae::ObjProp prop) : Obj{prop} {}
  std::string label;
  AE_OBJECT_REFLECT(AE_MMBR(label))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, label); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, label); }
};
APPTRAVERSE_REGISTER(LegacyEditorPrefab);
int main(int argc, char** argv) {
  if (argc != 2) return 2;
  EnsureCoreObjectRegistration();
  ae::RamDomainStorage backing, user;
  constexpr ae::ObjId origin{0x7e203001}, clone_id{0x7e203100};
  { ae::Domain domain{backing}; auto source = LegacyEditorPrefab::ptr::Create(ae::CreateWith{domain}.with_id(origin));
    source->label = "Shared editor controls"; source->SetObjectScope({origin, {}, true}); source.Save(); }
  OverlayDomainStorage overlay{user, backing, {origin}}; ae::Domain domain{overlay};
  auto source = LegacyEditorPrefab::ptr::Declare(ae::CreateWith{domain}.with_id(origin)).Load();
  if (!source) return 3;
  auto clone = CloneCanonicalRoot(domain, *source, domain,
      {.stable_origin=origin, .stable_prefab_ids={origin}, .new_root_id=clone_id, .persist_layers_to_target_storage=true});
  if (!clone) return 4;
  auto typed = LegacyEditorPrefab::ptr{clone.root}; typed->label = "USER override"; typed.Save();
  if (!SaveUserStorageFile(user, std::filesystem::path{argv[1]})) return 5;
  std::cout << "PASS frozen editor prefab S0 clone writer\n";
}
