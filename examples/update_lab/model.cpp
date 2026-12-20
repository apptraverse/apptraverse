#include "model.h"
#include "apptraverse/runtime_node.h"
#include "apptraverse/distill.h"
namespace update_lab {
APPTRAVERSE_REGISTER(TextObject);
APPTRAVERSE_REGISTER(Image);
APPTRAVERSE_REGISTER(ImageControl);
APPTRAVERSE_REGISTER(TextureVariant);
APPTRAVERSE_REGISTER(LocalizationState);
APPTRAVERSE_REGISTER(LocalizedString);
APPTRAVERSE_REGISTER(SupplyDefinition);
APPTRAVERSE_REGISTER(UserState);
APPTRAVERSE_REGISTER(UserChanged);
APPTRAVERSE_REGISTER(DeviceState);
APPTRAVERSE_REGISTER(LocalChanged);
APPTRAVERSE_REGISTER(DownloadNode);
APPTRAVERSE_REGISTER(DownloadChanged);
APPTRAVERSE_REGISTER(LabView);
APPTRAVERSE_REGISTER(PrefabCatalog);
void RegisterModel() { apptraverse::EnsureCoreObjectRegistration(); apptraverse::EnsureClientLocalStateRegistration(); }
namespace {
template<class T>
ae::ObjPtr<T> Instantiate(ae::Domain& target, ae::ObjPtr<T> const& source) {
  auto reference = source;
  auto prefab = reference.Load();
  if (!prefab) Fail("cannot load prefab " + std::to_string(source.id().id()));
  auto result = apptraverse::CloneCanonicalRoot(*prefab->domain, *prefab, target,
      {.stable_origin = source.id(), .stable_prefab_ids = {source.id()}});
  if (!result) Fail("cannot clone prefab " + std::to_string(source.id().id()) +
      " (clone error " + std::to_string(static_cast<int>(result.error)) + ")");
  return ae::ObjPtr<T>{result.root};
}
}
bool ReadImageIdentity(ae::RamDomainStorage& storage, ae::ObjId control, ImageIdentity& data) {
  if (!storage.state.contains(control)) return false;
  ae::Domain domain{storage};
  auto object = ImageControl::ptr::Declare(ae::CreateWith{domain}.with_id(control)).Load();
  auto image = object->image.Load();
  data = {object->image.id().id(), image->revision};
  return true;
}
bool ReadImage(ae::RamDomainStorage& storage, ae::ObjId control, ImageData& data) {
  if (!storage.state.contains(control)) return false;
  ae::Domain domain{storage};
  auto object = ImageControl::ptr::Declare(ae::CreateWith{domain}.with_id(control)).Load();
  auto image = object->image.Load();
  data = {object->image.id().id(), image->revision, image->jpeg};
  return true;
}
bool ReadLanguage(ae::RamDomainStorage& storage, Resource const& resource, LanguagePack& language) {
  ae::ObjId root{resource.root};
  if (!storage.state.contains(root)) return false;
  ae::Domain domain{storage};
  auto state = apptraverse::LoadApplication<LocalizationState>(domain, root);
  language = {state->locale, {}, {}};
  for (auto const& entry : state->strings) language.text.push_back(entry.Load()->value);
  return ValidPack(language, resource.locale);
}
void UserState::Apply(UserChanged const& e) {
  if (e.action == 0) { language = e.text; release = e.value; }
  if (e.action == 1) note = e.text;
  if (e.action == 2) {
    // Older stored occurrences carry their initial name only on the clone.
    if (!e.text.empty()) e.clone.Load()->name = e.text;
    clones.push_back(e.clone);
  }
  if (e.action == 3 && e.value < clones.size()) clones[e.value].Load()->name = e.text;
  if (e.action == 5 && e.value <= static_cast<unsigned>(TextureQuality::High))
    texture_quality = static_cast<TextureQuality>(e.value);
#if UPDATE_LAB_SCHEMA
  if (e.action == 4 && e.value < clones.size()) {
    auto clone = clones[e.value].Load();
    clone->badge = e.text;
    clone->badge_available = true;
    clone->owns_badge = true;
  }
#endif
  NoteMaterializedChange();
}
void UserState::Change(unsigned action, std::string text, unsigned value, TextObject::ptr clone) {
  auto e = Instantiate(*domain, event_prefab);
  e->action = action; e->text = std::move(text); e->value = value; e->clone = std::move(clone);
  Commit(std::move(e));
}
void DeviceState::Apply(LocalChanged const& e) {
  x = e.x; y = e.y; width = e.width; height = e.height; bytes_per_second = e.rate;
  NoteMaterializedChange();
}
void DeviceState::Change(int px, int py, int w, int h, unsigned rate) {
  auto e = Instantiate(*domain, event_prefab);
  e->x = px; e->y = py; e->width = w; e->height = h; e->rate = rate;
  CommitLocal(std::move(e));
}
void DownloadNode::Apply(DownloadChanged const& e) {
  if (e.next.epoch < state.epoch) return;
  state = e.next;
  NoteMaterializedChange();
}
void DownloadNode::Change(DownloadSnapshot snapshot) {
  auto e = Instantiate(*domain, event_prefab);
  e->next = std::move(snapshot);
  CommitLocal(std::move(e));
}
#if UPDATE_LAB_SCHEMA
void TextObject::RefreshInheritedBadge() {
  if (owns_badge) return;
  auto& storage = domain->domain_storage();
  owns_badge = storage.Load({obj_id, kClassId, 1}).result == ae::DomainLoadResult::kLoaded;
  if (owns_badge) return;
  if (storage.Load({origin_id(), kClassId, 1}).result != ae::DomainLoadResult::kLoaded) {
    badge.clear();
    badge_available = false;
    return;
  }
  ae::DomainGraph graph{domain};
  if (!graph.LoadVersion(ae::Version<1>{}, *this, obj_id).IsOk()) Fail("S1 origin load failed");
}
#endif
TextObject::ptr ClonePrefab(ae::Domain& domain, TextObject::ptr const& source) {
  auto clone = Instantiate(domain, source);
#if UPDATE_LAB_SCHEMA
  // Creation takes the current prefab's complete state. Only instances born
  // before S1 can inherit that unsaved layer by origin on a future release.
  clone->owns_badge = clone->badge_available;
#endif
  return clone;
}
}
