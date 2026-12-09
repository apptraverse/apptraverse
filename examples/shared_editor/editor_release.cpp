#include "editor_update.h"
#include <algorithm>
#include "../update_lab/wire.h"
#include "apptraverse/single_file_user_storage.h"

namespace apptraverse::example::shared_editor {
APPTRAVERSE_REGISTER(ReleaseImage);
APPTRAVERSE_REGISTER(ReleaseImageControl);
APPTRAVERSE_REGISTER(ReleaseLocalization);
APPTRAVERSE_REGISTER(ReleaseDefinition);
void EnsureEditorReleaseRegistration() { EnsureCoreObjectRegistration(); }
ae::ObjId EditorLocaleId(std::string const& locale) {
  if (locale == "en") return ae::ObjId{0x7e201001};
  if (locale == "ru") return ae::ObjId{0x7e201002};
  if (locale == "de") return ae::ObjId{0x7e201003};
  return {};
}

ae::RamDomainStorage BuildEditorLocale(std::string const& locale) {
  EnsureEditorReleaseRegistration();
  ae::RamDomainStorage storage;
  if (!EditorLocaleId(locale).is_valid()) return storage;
  ae::Domain domain{storage};
  auto object = ReleaseLocalization::ptr::Create(
      ae::CreateWith{domain}.with_id(EditorLocaleId(locale)));
  object->locale = locale;
  // Native controls consume these strings through normal localization Events.
  if (locale == "en") object->text = {"Shared editor", "Join", "Undo", "Redo", "Sign in", "Register", "Sign out", "Invite", "Language", "Download language", "Check for updates", "Download release", "Apply data", "Restart and apply", "Pause", "Resume"};
  if (locale == "ru") object->text = {"Общий редактор", "Подключиться", "Отменить", "Повторить", "Войти", "Регистрация", "Выйти", "Пригласить", "Язык", "Загрузить язык", "Проверить обновления", "Загрузить версию", "Применить данные", "Перезапустить и применить", "Пауза", "Продолжить"};
  if (locale == "de") object->text = {"Gemeinsamer Editor", "Beitreten", "Rückgängig", "Wiederholen", "Anmelden", "Registrieren", "Abmelden", "Einladen", "Sprache", "Sprache laden", "Updates prüfen", "Version laden", "Daten anwenden", "Neu starten und anwenden", "Pause", "Fortsetzen"};
  object->SetObjectScope({object.id(), {}, true});
  object.Save();
  return storage;
}

ae::RamDomainStorage BuildEditorRelease(unsigned release,
                                        std::filesystem::path const& assets) {
  EnsureEditorReleaseRegistration();
  ae::RamDomainStorage storage = BuildEditorLocale("en");
  if (release > 2) return {};
  ae::Domain domain{storage};
  bool const newer = release >= 2;
  auto image = ReleaseImage::ptr::Create(ae::CreateWith{domain}.with_id(
      ae::ObjId{newer ? 0x7e202002U : 0x7e202001U}));
  image->revision = newer ? 1 : 0;
  if (!update_lab::ReadFile(assets / (newer ? "mark-r2.png" : "mark-r0.png"), image->png))
    return {};
  image->SetObjectScope({kEditorReleaseId, {}, true});
  image.Save();
  ReleaseImageControl::ptr control;
  if (newer) {
    control = ReleaseImageControl::ptr::Create(
        ae::CreateWith{domain}.with_id(kEditorImageControlId));
    control->image = image;
    control->SetObjectScope({kEditorReleaseId, {}, true});
    control.Save();
  }
  auto definition = ReleaseDefinition::ptr::Create(
      ae::CreateWith{domain}.with_id(kEditorReleaseId));
  definition->release = release;
  definition->executable = newer ? 1 : 0;
  definition->locales = release == 0 ? std::vector<std::string>{"en", "ru"}
                                   : std::vector<std::string>{"en", "ru", "de"};
  definition->app_icon = image;
  definition->image_control = control;
  definition->SetObjectScope({kEditorReleaseId, {}, true});
  definition.Save();
  return storage;
}

bool AdoptEditorReleaseSupply(ae::RamDomainStorage& backing, ae::Domain& domain,
                              std::vector<std::uint8_t> const& native,
                              ReleaseDefinition::ptr& definition) {
  EnsureEditorReleaseRegistration();
  ae::RamDomainStorage incoming;
  if (!DeserializeNativeStorage(incoming, native) ||
      !incoming.state.contains(kEditorReleaseId)) return false;
  for (auto const& [id, state] : incoming.state) backing.state[id] = state;
  for (auto const& [id, scope] : incoming.object_scopes) backing.object_scopes[id] = scope;
  ae::DomainGraph graph{&domain};
  if (definition.is_valid()) {
    bool const loaded = graph.LoadVersion(ae::Version<0>{}, *definition,
                                           definition.id()).IsOk();
    return loaded;
  }
  auto loaded = graph.LoadRoot(kEditorReleaseId);
  if (!loaded || loaded->GetClassId() != ReleaseDefinition::kClassId) return false;
  definition = ReleaseDefinition::ptr{&domain, kEditorReleaseId, {}, loaded};
  return true;
}
}
