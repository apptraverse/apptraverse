#pragma once
#include "editor_update.h"
#include "apptraverse/node_for.h"
#include "apptraverse/event_for.h"
namespace apptraverse::example::shared_editor::gui {
inline ae::ObjId UiUserRootId(){return ae::ObjId{0x7e210001};}
class EditorUiUserEvent;
class EditorUiUserRoot:public NodeFor<EditorUiUserRoot>{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::EditorUiUserRoot",EditorUiUserRoot,Node,0)
 protected:EditorUiUserRoot()=default;
 public:
  explicit EditorUiUserRoot(ae::ObjProp p):NodeFor{p}{}
  ReleaseControlPrefab::ptr control;
  AE_OBJECT_REFLECT(AE_MMBR(control))
  template<class D>void Load(ae::Version<0>,D& d){d(base_,control);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_,control);}
  void Adopt(ReleaseControlPrefab::ptr clone);
  void SetLabel(std::string label);
  void Apply(EditorUiUserEvent const& event);
};
class EditorUiUserEvent:public EventFor<EditorUiUserRoot,EditorUiUserEvent>{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::EditorUiUserEvent",EditorUiUserEvent,Event,0)
 protected:EditorUiUserEvent()=default;
 public:
  explicit EditorUiUserEvent(ae::ObjProp p):EventFor{p}{}
  ReleaseControlPrefab::ptr control;std::string label;bool set_label{};
  AE_OBJECT_REFLECT(AE_MMBR(control),AE_MMBR(label),AE_MMBR(set_label))
  template<class D>void Load(ae::Version<0>,D& d){d(base_,control,label,set_label);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_,control,label,set_label);}
};
void EnsureEditorUiUserRegistration();
bool SaveEditorUiUser(EditorUiUserRoot& root,ae::RamDomainStorage const& user,ae::RamDomainStorage& output);
}
