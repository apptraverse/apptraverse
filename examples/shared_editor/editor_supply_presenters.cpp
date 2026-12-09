#include "editor_supply_presenters.h"
#include "apptraverse/ui/ui_native_presenter_schema.h"
namespace apptraverse::example::shared_editor::gui {
#define EDITOR_PORTABLE_PRESENTER(Type, Base, Name) \
class Type : public Base { \
  APPTRAVERSE_NAMED_OBJECT(Name,Type,Base,0) \
 protected: Type()=default; \
 public: explicit Type(ae::ObjProp p):Base{p}{} \
  template<class D>void Load(ae::Version<0>,D& d){d(base_);} \
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);} \
}; \
APPTRAVERSE_REGISTER(Type)
EDITOR_PORTABLE_PRESENTER(PortableWindowPresenter,ui::UiDesktopWindowPresenter,ui::native_schema::kWindow);
EDITOR_PORTABLE_PRESENTER(PortableTextPresenter,ui::UiTextControlPresenter,ui::native_schema::kText);
EDITOR_PORTABLE_PRESENTER(PortableButtonPresenter,ui::UiPushButtonPresenter,ui::native_schema::kPushButton);
EDITOR_PORTABLE_PRESENTER(PortableDocumentPresenter,ui::UiTextControlPresenter,"apptraverse::example::shared_editor::gui::NativeDocumentPresenter");
EDITOR_PORTABLE_PRESENTER(PortableCredentialsPresenter,ui::UiTextControlPresenter,"apptraverse::example::shared_editor::gui::NativeCredentialsPresenter");
EDITOR_PORTABLE_PRESENTER(PortableLogoPresenter,EditorLogoPresenter,"apptraverse::example::shared_editor::gui::NativeLogoPresenter");
EDITOR_PORTABLE_PRESENTER(PortableListPresenter,ui::UiListContainerPresenter,ui::native_schema::kList);
class PortableChoicePresenter:public PortableListPresenter{
  APPTRAVERSE_NAMED_OBJECT("apptraverse::example::shared_editor::gui::NativeChoicePresenter",PortableChoicePresenter,PortableListPresenter,0)
 protected:PortableChoicePresenter()=default;
 public:
  explicit PortableChoicePresenter(ae::ObjProp p):PortableListPresenter{p}{}
  template<class D>void Load(ae::Version<0>,D& d){d(base_);}
  template<class D>void Save(ae::Version<0>,D& d)const{d(base_);}
  bool EnabledForPresentation()const override{return static_cast<EditorChoice const&>(*container).shown;}
};
APPTRAVERSE_REGISTER(PortableChoicePresenter);
#undef EDITOR_PORTABLE_PRESENTER
void ConfigurePortableFactories(std::function<void(ui::UiDeviceState&)> prepare) {
  ConfigureFactories({
      [](ae::Domain& d) { return PortableWindowPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return PortableTextPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return PortableDocumentPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return PortableButtonPresenter::ptr::Create(ae::CreateWith{d}); },
      prepare ? std::move(prepare) : std::function<void(ui::UiDeviceState&)>{[](ui::UiDeviceState&) {}},
      [](ae::Domain& d) { return PortableCredentialsPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return PortableLogoPresenter::ptr::Create(ae::CreateWith{d}); },
      [](ae::Domain& d) { return PortableChoicePresenter::ptr::Create(ae::CreateWith{d}); }});
}
}
