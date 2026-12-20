#pragma once
#include <cstdlib>
#include <utility>
#include "editor_update.h"
#include "apptraverse/node_for.h"
#include "apptraverse/event_for.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_clone.h"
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
inline constexpr ae::ObjId kEditorUiUserEventPrefabsId{0x7e220010};
class EditorUiUserEventPrefabs final : public ae::Obj {
  APPTRAVERSE_NAMED_OBJECT(
      "apptraverse::example::shared_editor::gui::EditorUiUserEventPrefabs",
      EditorUiUserEventPrefabs, ae::Obj, 0)
 protected:
  EditorUiUserEventPrefabs() = default;
 public:
  explicit EditorUiUserEventPrefabs(ae::ObjProp prop) : Obj{prop} {}
  EditorUiUserEvent::ptr edit;
  AE_OBJECT_REFLECT(AE_MMBR(edit))
  template<class D> void Load(ae::Version<0>, D& d) { d(base_, edit); }
  template<class D> void Save(ae::Version<0>, D& d) const { d(base_, edit); }
};

namespace detail {
template<class Prefabs>
typename Prefabs::ptr LoadUiEventPrefabs(ae::Domain& domain, ae::ObjId id) {
  auto prefabs = Prefabs::ptr::Declare(ae::CreateWith{domain}.with_id(id));
  if (!prefabs.Load()) {
    WriteFatalStderr("Could not load the authored SharedEditor UI Event prefabs\n");
    std::abort();
  }
  return prefabs;
}

template<class T>
ae::ObjPtr<T> InstantiateUiEventPrefab(ae::Domain& domain, ae::ObjPtr<T> source) {
  auto loaded = source.Load();
  if (loaded) {
    auto clone = CloneCanonicalRoot(domain, *loaded, domain,
        {.stable_origin = source.id(), .stable_prefab_ids = {source.id()}});
    if (clone) return ae::ObjPtr<T>{std::move(clone.root)};
  }
  WriteFatalStderr("Could not instantiate an authored SharedEditor UI Event\n");
  std::abort();
}
}  // namespace detail

void EnsureEditorUiUserRegistration();
bool SaveEditorUiUser(EditorUiUserRoot& root,ae::RamDomainStorage const& user,ae::RamDomainStorage& output);
}
