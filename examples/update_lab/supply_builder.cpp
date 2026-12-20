#include "model.h"
#include "apptraverse/distill.h"
#include <array>
#include "image_fixtures.h"
namespace update_lab {
ae::RamDomainStorage BuildRuntimePrefabs() {
  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  auto user = UserChanged::ptr::Create(ae::CreateWith{domain}.with_id(kUserChangedPrefabId));
  user->action = 0; user->value = 0; user->text = ""; user->clone = {};
  user->SetObjectScope({kUserChangedPrefabId, {}, true});
  user.Save();

  auto local = LocalChanged::ptr::Create(ae::CreateWith{domain}.with_id(kLocalChangedPrefabId));
  local->x = 0; local->y = 0; local->width = 0; local->height = 0; local->rate = 0;
  local->SetObjectScope({kLocalChangedPrefabId, {}, true});
  local.Save();

  auto download = DownloadChanged::ptr::Create(ae::CreateWith{domain}.with_id(kDownloadChangedPrefabId));
  download->next = {0, {0, "en", InstallMode::Preferred}, "idle", "", {}, {}};
  download->SetObjectScope({kDownloadChangedPrefabId, {}, true});
  download.Save();

  // This executable-owned graph can be paired with a previously packaged
  // release. Each release still owns the TextObject at this stable ID.
  auto const lazy = ae::ObjFlags::kUnloadedByDefault | ae::ObjFlags::kUnloaded;
  auto catalog = PrefabCatalog::ptr::Create(ae::CreateWith{domain}.with_id(kPrefabCatalogId));
  catalog->text = TextObject::ptr::Declare(ae::CreateWith{domain}.with_id(kPrefabId).with_flags(lazy));
  catalog->user_changed = UserChanged::ptr::Declare(ae::CreateWith{domain}.with_id(kUserChangedPrefabId).with_flags(lazy));
  catalog->local_changed = LocalChanged::ptr::Declare(ae::CreateWith{domain}.with_id(kLocalChangedPrefabId).with_flags(lazy));
  catalog->download_changed = DownloadChanged::ptr::Declare(ae::CreateWith{domain}.with_id(kDownloadChangedPrefabId).with_flags(lazy));
  catalog->SetObjectScope({kPrefabCatalogId, {}, true});
  catalog.Save();
  return storage;
}
ae::RamDomainStorage BuildSupply(unsigned release, bool lifecycle) {
  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  auto p = TextObject::ptr::Create(ae::CreateWith{domain}.with_id(kPrefabId));
  p->name = "A";
#if UPDATE_LAB_SCHEMA
  p->badge_available = !lifecycle && release >= 3;
  if (p->badge_available) p->badge = "S1 / prefab R3";
#endif
  p->SetObjectScope({kPrefabId, {}, true});
  auto definition = SupplyDefinition::ptr::Create(ae::CreateWith{domain}.with_id(kSupplyId));
  definition->release = release;
  definition->languages = lifecycle || release < 2 ? std::vector<std::string>{"en", "ru"}
                                    : std::vector<std::string>{"en", "ru", "de"};
  definition->SetObjectScope({kSupplyId, {}, true});
  p.Save(); definition.Save();
  return storage;
}
LanguagePack BuildLanguage(unsigned release, std::string const& language, std::string_view app) {
  LanguagePack p;
  p.locale = language;
  if (language == "en") p.text = {"Update laboratory", release == 0 ? "Hello! Original translation." : "Hello! Revised translation.", "Language", "Version", "Portable note", "Save note", "Add clone", "Clone", "Downloading", "Ready", "Download failed", "Slow connection", "Restarting", "Prefab", "Try broken update", "Export USER", "Import USER"};
  if (language == "ru") p.text = {"Лаборатория обновлений", release == 0 ? "Привет! Исходный перевод." : "Здравствуйте! Обновлённый перевод.", "Язык", "Версия", "Переносимая заметка", "Сохранить заметку", "Добавить клон", "Клон", "Загрузка", "Готово", "Ошибка загрузки", "Медленное соединение", "Перезапуск", "Префаб", "Проверить сбой обновления", "Экспорт USER", "Импорт USER"};
  if (language == "de") p.text = {"Update-Labor", "Hallo! Neu hinzugefügte Sprache.", "Sprache", "Version", "Übertragbare Notiz", "Notiz speichern", "Klon hinzufügen", "Klon", "Herunterladen", "Bereit", "Download fehlgeschlagen", "Langsame Verbindung", "Neustart", "Vorlage", "Fehlerhaftes Update testen", "USER exportieren", "USER importieren"};
  if (language == "ru" && release >= 3) p.text[Ready] = "Готово к работе";
  if (!app.empty()) {
    constexpr std::array english_greetings{"Hello! This is the original content.", "Hello! The text has been revised.",
        "Hello! This is the second content update.", "Hello! This is the latest content."};
    constexpr std::array russian_greetings{"Привет! Это исходный текст.", "Здравствуйте! Текст обновился.",
        "Привет! Это второе обновление текста.", "Здравствуйте! Это последняя версия текста."};
    bool english = language == "en";
    p.text[Title] = (english ? "App lifecycle · " : "Жизненный цикл · ") + std::string{app};
    p.text[Greeting] = english ? english_greetings.at(release) : russian_greetings.at(release);
    auto extra = english ? std::array{"Check for updates", "Update data only (.bin)", "Update with EXE", "Installed",
        "Available", "Up to date", "Checking for updates…", "Progress"} :
        std::array{"Проверить обновления", "Обновить только .bin", "Обновить с EXE", "Установлено",
        "Доступно", "Установлена последняя версия", "Проверка обновлений…", "Прогресс"};
    p.text.insert(p.text.end(), extra.begin(), extra.end());
  }
  // Deliberate demo ballast, not part of the compression benchmark corpus.
  p.payload.resize(language == "en" ? 0 : 384 * 1024);
  std::uint32_t value = 0x6539b731;
  for (auto& byte : p.payload) { value ^= value << 13; value ^= value >> 17; value ^= value << 5; byte = static_cast<std::uint8_t>(value); }
  return p;
}
namespace {
ae::ObjId LanguageRoot(std::string const& locale) {
  if (locale == "en") return ae::ObjId{0x7b200001};
  if (locale == "ru") return ae::ObjId{0x7b200002};
  if (locale == "de") return ae::ObjId{0x7b200003};
  Fail("unknown publisher locale");
}
void AddLocalization(ae::RamDomainStorage& storage, unsigned release, std::string const& locale, std::string_view app) {
  ae::Domain domain{storage};
  auto state = LocalizationState::ptr::Create(ae::CreateWith{domain}.with_id(LanguageRoot(locale)));
  auto data = BuildLanguage(release, locale, app);
  state->locale = locale; state->fixture_data = std::move(data.payload);
  state->SetObjectScope({state.id(), {}, true});
  auto first_string = 0x7b300000U + (state.id().id() & 0xffU) * 256;
  for (unsigned i = 0; i < data.text.size(); ++i) {
    auto string = LocalizedString::ptr::Create(ae::CreateWith{domain}.with_id(ae::ObjId{first_string + i}));
    string->value = std::move(data.text[i]);
    string->SetObjectScope({state.id(), {}, true});
    string.Save();
    state->strings.push_back(std::move(string));
  }
  state.Save();
}
}
ae::RamDomainStorage BuildInstalledBootstrap() {
  ae::RamDomainStorage storage;
  ae::Domain domain{storage};
  auto bootstrap = LocalizedString::ptr::Create(ae::CreateWith{domain}.with_id(kBootstrapId));
  bootstrap->value = "UpdateLab native install bootstrap 1";
  bootstrap->SetObjectScope({kBootstrapId, {}, true}); bootstrap.Save();
  return storage;
}
namespace {
void AddImage(ae::RamDomainStorage& storage, ae::ObjId control_id, ae::ObjId image_id,
              ae::ObjId owner, unsigned revision, Bytes jpeg) {
  ae::Domain domain{storage};
  auto image = Image::ptr::Create(ae::CreateWith{domain}.with_id(image_id));
  image->revision = revision; image->jpeg = std::move(jpeg);
  image->SetObjectScope({owner, {}, true}); image.Save();
  auto control = ImageControl::ptr::Create(ae::CreateWith{domain}.with_id(control_id));
  control->image = image;
  control->SetObjectScope({owner, {}, true}); control.Save();
}
template<std::size_t N> Bytes Jpeg(unsigned char const (&data)[N]) { return {data, data + N}; }
}
ae::RamDomainStorage BuildCompleteSupply(unsigned release, std::string_view app, bool install_files) {
  auto storage = BuildSupply(release, !app.empty());
  AddLocalization(storage, release, "en", app);
  AddLocalization(storage, release, "ru", app);
  if (app.empty() && release >= 2) AddLocalization(storage, release, "de", app);
  if (install_files) {
    auto bootstrap = BuildInstalledBootstrap();
    storage.state.merge(bootstrap.state); storage.object_scopes.merge(bootstrap.object_scopes);
    // Installed artwork changes in R2; optional Russian artwork changes in R3.
    AddImage(storage, kImageControlId, ae::ObjId{0x7b500001}, kImageControlId, release >= 2 ? 1U : 0U,
             release >= 2 ? Jpeg(fixtures::kInstalled1) : Jpeg(fixtures::kInstalled0));
    AddImage(storage, kLocalizedImageControlId, ae::ObjId{0x7b500002}, LanguageRoot("ru"), release >= 3 ? 1U : 0U,
             release >= 3 ? Jpeg(fixtures::kRussian1) : Jpeg(fixtures::kRussian0));
  }
  return storage;
}
DistilledRelease DistillRelease(unsigned release, std::string_view app, bool install_files) {
  DistilledRelease result;
  if (install_files && app.empty()) Fail("install-file placement requires a named application");
  auto graph = BuildCompleteSupply(release, app, install_files);
  ae::Domain domain{graph};
  auto supply = SupplyDefinition::ptr::Declare(ae::CreateWith{domain}.with_id(kSupplyId)).Load();
  result.definition = {release, release >= 3 ? 1U : 0U, (install_files ? "supply-cache/" : "supply/") + std::to_string(release), {}};
  // Policy addresses ownership roots, never individual child IDs or file paths.
  // InstallFile is the default for named applications.
  std::map<ae::ObjId, RootDeclaration> declarations;
  for (auto const& [id, layers] : graph.state) {
    auto scope = graph.object_scopes.find(id);
    auto owner = scope == graph.object_scopes.end() ? id : scope->second.root_id;
    declarations.try_emplace(owner, RootDeclaration{owner, install_files ? RootPlacement::InstallFile : RootPlacement::Embedded, {}});
  }
  if (install_files) declarations.at(kBootstrapId).placement = RootPlacement::Embedded;
  for (auto const& locale : supply->languages) {
    auto root = LanguageRoot(locale);
    if (locale == "ru" || locale == "de") declarations[root] = {root, RootPlacement::Download, locale};
    result.definition.languages.push_back({locale, {}, root.id(), release});
  }
  result.placement.release = release;
  for (auto const& [root, declaration] : declarations) result.placement.roots.push_back(declaration);
  for (auto& [id, layers] : graph.state) {
    auto scope = graph.object_scopes.find(id);
    auto owner = scope == graph.object_scopes.end() ? id : scope->second.root_id;
    auto const& declaration = declarations.at(owner);
    auto& partition = declaration.placement == RootPlacement::Embedded ? result.embedded :
        declaration.placement == RootPlacement::InstallFile ? result.install_file : result.downloads[declaration.download];
    partition.state[id] = std::move(layers);
    if (scope != graph.object_scopes.end()) partition.object_scopes[id] = scope->second;
  }
  for (auto& resource : result.definition.languages)
    if (result.downloads.contains(resource.locale)) resource.full = LanguageId(release, resource.locale);
  return result;
}
}
