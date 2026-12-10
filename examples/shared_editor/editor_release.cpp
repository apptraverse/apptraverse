#include "editor_update.h"
#include <algorithm>
#include "../update_lab/wire.h"
#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/object_clone.h"

namespace apptraverse::example::shared_editor {
APPTRAVERSE_REGISTER(ReleaseImage);
APPTRAVERSE_REGISTER(ReleaseImageControl);
APPTRAVERSE_REGISTER(ReleaseLocalization);
APPTRAVERSE_REGISTER(ReleaseDefinition);
APPTRAVERSE_REGISTER(ReleaseControlPrefab);
APPTRAVERSE_REGISTER(ReleaseDeployment);
void EnsureEditorReleaseRegistration() { EnsureCoreObjectRegistration(); }
ReleaseDeployment::ptr BuildEditorDeployment(ae::Domain& domain, std::string accounts,
                                              std::string provider, std::string mailbox) {
  EnsureEditorReleaseRegistration();
  auto deployment = ReleaseDeployment::ptr::Create(ae::CreateWith{domain}.with_id(kEditorDeploymentId));
  deployment->accounts_uid = std::move(accounts);
  deployment->provider_uid = std::move(provider);
  deployment->mailbox_uid = std::move(mailbox);
  deployment->registration_parent_uid = "3ac93165-3d37-4970-87a6-fa4ee27744e4";
  deployment->push_uid.clear();
  deployment->SetObjectScope({kEditorDeploymentId, {}, true});
  deployment.Save();
  return deployment;
}
ae::ObjId EditorLocaleId(std::string const& locale) {
  if (locale == "en") return ae::ObjId{0x7e201001};
  if (locale == "ru") return ae::ObjId{0x7e201002};
  if (locale == "de") return ae::ObjId{0x7e201003};
  return {};
}

ae::RamDomainStorage BuildEditorLocale(std::string const& locale, unsigned release) {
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
  if (locale == "en") {
    std::vector<std::string> labels{"Email", "Password", "Host ID", "Shared document", "Release", "Use language", "Copy invitation", "Invitation copied", "Could not copy invitation"};
    object->text.insert(object->text.end(), labels.begin(), labels.end());
  }
  if (locale == "ru") {
    std::vector<std::string> labels{"Электронная почта", "Пароль", "ID ведущего", "Общий документ", "Версия", "Выбрать язык", "Копировать приглашение", "Приглашение скопировано", "Не удалось скопировать приглашение"};
    object->text.insert(object->text.end(), labels.begin(), labels.end());
  }
  if (locale == "de") {
    std::vector<std::string> labels{"E-Mail", "Passwort", "Host-ID", "Gemeinsames Dokument", "Version", "Sprache verwenden", "Einladung kopieren", "Einladung kopiert", "Einladung konnte nicht kopiert werden"};
    object->text.insert(object->text.end(), labels.begin(), labels.end());
  }
  if (locale == "en") object->text.push_back("Sign in with Google");
  if (locale == "ru") object->text.push_back("Войти через Google");
  if (locale == "de") object->text.push_back("Mit Google anmelden");
  if (locale == "ru" && release >= 2) object->text[UpdateTitle] = "Совместный редактор";
  object->SetObjectScope({object.id(), {}, true});
  object.Save();
  return storage;
}

ae::RamDomainStorage BuildEditorRelease(unsigned release,
                                        std::filesystem::path const& assets, std::string registration_parent_uid, std::string push_uid) {
  EnsureEditorReleaseRegistration();
  ae::RamDomainStorage storage = BuildEditorLocale("en");
  if (release > 2) return {};
  ae::Domain domain{storage};
  bool const newer = release >= 2;
  auto deployment = BuildEditorDeployment(domain);
  if (!registration_parent_uid.empty()) {
    deployment->registration_parent_uid = std::move(registration_parent_uid);
    deployment.Save();
  }
  if (!push_uid.empty()) { deployment->push_uid = std::move(push_uid); deployment.Save(); }
  auto image = ReleaseImage::ptr::Create(ae::CreateWith{domain}.with_id(
      ae::ObjId{newer ? 0x7e202002U : 0x7e202001U}));
  image->revision = newer ? 1 : 0;
  if (!update_lab::ReadFile(assets / (newer ? "mark-r2.png" : "mark-r0.png"), image->png))
    return {};
  image->SetObjectScope({kEditorReleaseId, {}, true});
  image.Save();
  auto prefab = ReleaseControlPrefab::ptr::Create(
      ae::CreateWith{domain}.with_id(kEditorControlPrefabId));
  prefab->label = "Shared document";
  prefab->badge = newer ? "S1 / R2" : "";
  prefab->source_s1 = newer; prefab->owns_badge = false;
  prefab->SetObjectScope({kEditorControlPrefabId, {}, true});
  prefab.Save();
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
  definition->control_prefab = prefab;
  definition->deployment = deployment;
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
    if (!graph.LoadVersion(ae::Version<0>{}, *definition, definition.id()).IsOk()) return false;
    auto layer = backing.Load({kEditorReleaseId, ReleaseDefinition::kClassId, 1});
    if (layer.result == ae::DomainLoadResult::kLoaded &&
        !graph.LoadVersion(ae::Version<1>{}, *definition, definition.id()).IsOk()) return false;
  } else {
    auto loaded = graph.LoadRoot(kEditorReleaseId);
    if (!loaded || loaded->GetClassId() != ReleaseDefinition::kClassId) return false;
    definition = ReleaseDefinition::ptr{&domain, kEditorReleaseId, {}, loaded};
  }
  // A deployment can already be loaded by the embedded GUI bootstrap. Native
  // constant replacement must hydrate that same object before SDK startup.
  if (definition->deployment.is_valid()) {
    auto deployment = definition->deployment.Load();
    if (!deployment || !graph.LoadVersion(ae::Version<0>{}, *deployment, deployment->obj_id).IsOk()) return false;
    if (backing.Load({deployment->obj_id, ReleaseDeployment::kClassId, 1}).result == ae::DomainLoadResult::kLoaded &&
        !graph.LoadVersion(ae::Version<1>{}, *deployment, deployment->obj_id).IsOk()) return false;
    if (backing.Load({deployment->obj_id, ReleaseDeployment::kClassId, 2}).result == ae::DomainLoadResult::kLoaded &&
        !graph.LoadVersion(ae::Version<2>{}, *deployment, deployment->obj_id).IsOk()) return false;
  }
  return true;
}
ReleaseControlPrefab::ptr CloneEditorControlPrefab(ae::Domain& domain) {
  auto source = ReleaseControlPrefab::ptr::Declare(ae::CreateWith{domain}.with_id(kEditorControlPrefabId));
  auto loaded = source.Load();
  if (!loaded) return {};
  auto clone = CloneCanonicalRoot(domain, *loaded, domain,
      {.stable_origin = kEditorControlPrefabId, .stable_prefab_ids = {kEditorControlPrefabId}});
  if (!clone) return {};
  auto result = ReleaseControlPrefab::ptr{clone.root};
  result.Load()->owns_badge = false;
  return result;
}
bool UpgradeEditorControlClone(ae::Domain& domain, ReleaseControlPrefab& clone) {
  auto own = domain.domain_storage().Load({clone.obj_id, ReleaseControlPrefab::kClassId, 1});
  clone.owns_badge = own.result == ae::DomainLoadResult::kLoaded;
  auto inherited = domain.domain_storage().Load({clone.origin_id(), ReleaseControlPrefab::kClassId, 1});
  if (!clone.owns_badge && inherited.result != ae::DomainLoadResult::kLoaded) {
    clone.badge.clear(); clone.source_s1 = false; return true;
  }
  ae::DomainGraph graph{&domain};
  return graph.LoadVersion(ae::Version<1>{}, clone, clone.obj_id).IsOk();
}
}
