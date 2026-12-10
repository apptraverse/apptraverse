#include "editor_ui_user.h"
#include "apptraverse/object_serialization.h"
namespace apptraverse::example::shared_editor::gui {
APPTRAVERSE_REGISTER(EditorUiUserRoot);
APPTRAVERSE_REGISTER(EditorUiUserEvent);
void EnsureEditorUiUserRegistration(){(void)&g_apptraverse_registrar_EditorUiUserRoot;(void)&g_apptraverse_registrar_EditorUiUserEvent;}
void EditorUiUserRoot::Adopt(ReleaseControlPrefab::ptr clone){
  auto event=EditorUiUserEvent::ptr::Create(ae::CreateWith{*domain});
  event->control=std::move(clone);event->label.clear();event->set_label=false;Commit(event);
}
void EditorUiUserRoot::SetLabel(std::string label){
  if(control->label==label)return;
  auto event=EditorUiUserEvent::ptr::Create(ae::CreateWith{*domain});
  event->control={};event->label=std::move(label);event->set_label=true;Commit(event);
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
