#include "minimal_app_prepare.h"

#include "minimal_application.h"

#include "minimal_app_window_lifecycle.h"

#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/ui/ui_presented_window_lifecycle.h"
#include "apptraverse/ui/ui_window_presenter.h"

namespace apptraverse::example::minimal {
namespace {

void MaterializePresentedLabel(ui::UiLocalizationString::ptr const& label,
                               int language_index) {
  label->MaterializeLanguage(language_index);
}

void MaterializeListRowLabels(MinimalAppList& list, int language_index) {
  for (auto const& row : list.rows) {
    MaterializePresentedLabel(row->primary_text, language_index);
  }
}

void MaterializeWindowPresenterTitle(ui::UiWindowPresenter& presenter,
                                     int language_index) {
  presenter.title.Load();
  MaterializePresentedLabel(presenter.title, language_index);
}

int ActiveLanguageIndex(ui::UiWindowPresenter& main_window_presenter) {
  main_window_presenter.locale.Load();
  return main_window_presenter.locale->language_index();
}

void MaterializeMainWindowLocalizedContent(MinimalApplication& application,
                                           int language_index) {
  MaterializePresentedLabel(application.apply_button->label, language_index);
  MaterializePresentedLabel(application.auxiliary_opener->label, language_index);
  MaterializeListRowLabels(*application.row_list, language_index);
  MaterializeWindowPresenterTitle(
      *application.presenters.apply_button->window_presenter, language_index);
}

void MaterializeOpenAuxiliaryLocalizedContent(MinimalApplication& application,
                                              int language_index) {
  MaterializePresentedLabel(application.auxiliary.apply_button->label,
                            language_index);
  MaterializeListRowLabels(*application.auxiliary.row_list, language_index);
  MaterializePresentedLabel(application.auxiliary.closer->label, language_index);
  application.auxiliary.window->presenter.Load();
  MaterializeWindowPresenterTitle(*application.auxiliary.window->presenter,
                                  language_index);
}

bool HasCurrentRoot(ae::RamDomainStorage const& storage, ae::ObjId root, std::uint32_t type) {
  if (storage.state.empty() && storage.object_scopes.empty()) return true;
  auto const object = storage.state.find(root);
  if (object == storage.state.end() || !object->second) return false;
  auto const layer = object->second->find(type);
  return layer != object->second->end() && layer->second.size() == 1 &&
         layer->second.contains(0);
}

}  // namespace

bool ValidateMinimalAppPersistedPartitions(ae::RamDomainStorage const& user,
                                           ae::RamDomainStorage const& local) {
  if (user.state.contains(MinimalPresentationStateId()) ||
      !HasCurrentRoot(user, MinimalApplicationRootId(), MinimalApplication::kClassId)) {
    WriteFatalStderr("fatal: unsupported MinimalApp USER partition; preserve it and use a fresh S0 profile\n");
    return false;
  }
  if (local.state.contains(MinimalApplicationRootId()) ||
      !HasCurrentRoot(local, MinimalPresentationStateId(), MinimalPresentationState::kClassId)) {
    WriteFatalStderr("fatal: unsupported MinimalApp LOCAL partition; preserve it and use a fresh S0 profile\n");
    return false;
  }
  return true;
}

void PrepareMinimalApplicationForRun(MinimalApplication& application) {
  auto const detail_open = application.AuxiliaryIsOpen();
  ui::LoadPresentedWindow(application.main_window);
  application.apply_button.Load();
  application.row_list.Load();
  application.presenters.apply_button.Load();
  application.presenters.row_list.Load();
  application.presenters.auxiliary_opener.Load();
  application.auxiliary_opener.Load();

  int const language_index = ActiveLanguageIndex(
      *application.presenters.apply_button->window_presenter);
  MaterializeMainWindowLocalizedContent(application, language_index);

#if !defined(__EMSCRIPTEN__)
  if (detail_open) {
    application.LoadAuxiliaryPresentation();
    MaterializeOpenAuxiliaryLocalizedContent(application, language_index);
  } else {
    SealAuxiliaryWindowClosed(application);
  }
#else
  if (detail_open) {
    application.LoadAuxiliaryPresentation();
    MaterializeOpenAuxiliaryLocalizedContent(application, language_index);
  }
#endif
}

}  // namespace apptraverse::example::minimal
