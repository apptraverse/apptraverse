#include "editor_ui_user.h"
#include "apptraverse/object_serialization.h"
namespace apptraverse::example::shared_editor::gui {
APPTRAVERSE_REGISTER(EditorUiUserRoot);
APPTRAVERSE_REGISTER(EditorUiUserEvent);
APPTRAVERSE_REGISTER(EditorUiUserEventPrefabs);
void EnsureEditorUiUserRegistration() {
  (void)&g_apptraverse_registrar_EditorUiUserRoot;
  (void)&g_apptraverse_registrar_EditorUiUserEvent;
  (void)&g_apptraverse_registrar_EditorUiUserEventPrefabs;
}

namespace {
EditorUiUserEvent::ptr MakeUserEvent(ae::Domain& domain) {
  auto prefabs = detail::LoadUiEventPrefabs<EditorUiUserEventPrefabs>(
      domain, kEditorUiUserEventPrefabsId);
  return detail::InstantiateUiEventPrefab(domain, prefabs->edit);
}
}  // namespace

void EditorUiUserRoot::Adopt(ReleaseControlPrefab::ptr clone) {
  auto event = MakeUserEvent(*domain);
  event->control = std::move(clone);
  event->set_label = false;
  Commit(std::move(event));
}
void EditorUiUserRoot::SetLabel(std::string label) {
  if (control->label == label) return;
  auto event = MakeUserEvent(*domain);
  event->label = std::move(label);
  event->set_label = true;
  Commit(std::move(event));
}
void EditorUiUserRoot::Apply(EditorUiUserEvent const& event){
  if(event.set_label)control->label=event.label;else control=event.control;
  NoteMaterializedChange();
}
bool SaveEditorUiUser(EditorUiUserRoot& root,ae::RamDomainStorage const& user,ae::RamDomainStorage& output){
  ae::DomainGraph graph{root.domain};if(!graph.SaveRoot(root.domain->Find(root.obj_id),root.obj_id).IsOk())return false;
  ae::RamDomainStorage selected;
  for(auto id:CollectPersistedSerializationObjectIds(root)){
    if(root.domain->domain_storage().IsConstantObject(id))continue;
    auto found=user.state.find(id);if(found==user.state.end())continue;
    selected.state[id]=found->second;
    if(auto scope=user.ReadObjectScope(id))selected.object_scopes[id]=*scope;
  }
  if(!selected.state.contains(root.obj_id))return false;
  output=std::move(selected);return true;
}
}
