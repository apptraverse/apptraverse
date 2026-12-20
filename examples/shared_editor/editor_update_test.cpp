#include "editor_update.h"
#include "editor_model.h"
#include "../update_lab/state_package.h"
#include "../update_lab/install.h"
#include <chrono>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <thread>
#include "apptraverse/single_file_user_storage.h"

using namespace apptraverse;
using namespace apptraverse::example::shared_editor;
using namespace update_lab;
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " #x " line " << __LINE__ << '\n'; std::abort(); } } while (false)
template<class F> void Until(F predicate) {
  auto const timeout = std::chrono::steady_clock::now() + std::chrono::seconds{20};
  while (!predicate()) {
    CHECK(std::chrono::steady_clock::now() < timeout);
    std::this_thread::sleep_for(std::chrono::milliseconds{5});
  }
}
int main(int argc, char** argv) {
  if (argc != 2) return 2;
  auto temp = fs::canonical(fs::temp_directory_path());
  auto root = temp / ("apptraverse-editor-update-" + std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directories(root);
  auto store_root = root / "components";
  auto store = AppStore(store_root, "shared-editor");
  Catalog catalog{kCatalogFormat, 1, {}, {}, {{"windows-x64", {0, 1}}, {"linux-x64", {0, 1}}}, {{0, {0}}, {1, {0}}}};
  std::vector<ae::RamDomainStorage> graphs;
  auto add = [&](std::string id, fs::path path, Bytes bytes) {
    CHECK(AtomicWrite(store / path, bytes));
    catalog.components.push_back({std::move(id), bytes.size(), path.generic_string()});
  };
  for (unsigned i = 0; i < 2; ++i) {
    graphs.push_back(BuildEditorRelease(i, argv[1]));
    Release release{i, 0, "supply/" + std::to_string(i),
        {{"en", "", EditorLocaleId("en").id(), 0},
         {"ru", LanguageId(0, "ru"), EditorLocaleId("ru").id(), 0}}};
    if (i == 1) release.languages.push_back({"de", LanguageId(1, "de"), EditorLocaleId("de").id(), 1});
    add(release.supply, "supply-" + std::to_string(i) + ".ats", FullState(graphs.back(), i));
    catalog.releases.push_back(std::move(release));
  }
  add(LanguageId(0, "ru"), "ru.ats", FullState(BuildEditorLocale("ru"), 0));
  add(LanguageId(1, "de"), "de.ats", FullState(BuildEditorLocale("de"), 1));
  add(DeltaId(0, 1), "forward.ats", DeltaState(graphs[0], graphs[1], 0, 1));
  CHECK(AtomicWrite(store / "catalog.bin", Encode(catalog)));
  auto profile = root / "profile";
  // A genuine independent collaborative USER graph stays byte-identical while
  // the update preferences, resources and component graph evolve beside it.
  {
    ae::RamDomainStorage user;
    ae::Domain domain{user};
    auto document = CreateDocument(domain);
    auto event = ReplaceEvent::ptr::Create(ae::CreateWith{domain});
    CHECK(document->PrepareReplace(*event, 0, 0, "Independent collaborative USER", "owner"));
    document->Commit(event); document.Save();
    CHECK(SaveUserStorageFile(user, profile / "replica"));
  }
  Bytes original;
  CHECK(ReadFile(profile / "replica/user.bin", original));
  EditorUpdateOptions options{profile, {}, store_root, {}, 0};
  options.bytes_per_second = 0;
  {
    EditorUpdateSession session{options, {}};
    session.Start();
    Until([&] { return session.View().ready; });
    CHECK(session.View().installed_release == 0 && session.View().locale == "en");
    session.DownloadLocale("ru");
    Until([&] { auto v = session.View(); return v.candidate_ready &&
        std::find(v.installed_locales.begin(), v.installed_locales.end(), "ru") != v.installed_locales.end(); });
    CHECK(session.View().locale == "en");
    session.SelectLocale("ru");
    Until([&] { return session.View().locale == "ru"; });
    session.DownloadRelease(1);
    Until([&] { auto v = session.View(); return v.candidate_ready && v.candidate_release == 1; });
    CHECK(session.View().installed_release == 0);
    session.Stop();
  }
  {
    EditorUpdateSession session{options, {}};
    session.Start();
    Until([&] { auto v = session.View(); return v.ready && v.candidate_ready && v.candidate_release == 1; });
    CHECK(session.View().locale == "ru" && session.View().installed_release == 0);
    session.SelectCandidate();
    Until([&] { return session.View().installed_release == 1; });
    session.DownloadLocale("de");
    Until([&] { auto v = session.View(); return std::find(v.installed_locales.begin(), v.installed_locales.end(), "de") != v.installed_locales.end(); });
    session.SelectLocale("de");
    Until([&] { return session.View().locale == "de"; });
    CHECK(session.View().text.at(UpdateUndo) == "Rückgängig");
    session.DownloadRelease(0);
    Until([&] { return session.View().status == "Older releases require a retained local installation"; });
    CHECK(session.View().ready && session.View().installed_release == 1 && session.View().locale == "de");
    session.Stop();
  }
  Bytes after;
  CHECK(ReadFile(profile / "replica/user.bin", after) && after == original);
  // A real choice differs from prefetch: current English renders throughout
  // an unfinished Russian transfer, then the persisted desire switches once.
  auto desired_options = options;
  desired_options.profile = root / "desired";
  desired_options.bytes_per_second = 1;
  {
    EditorUpdateSession session{desired_options, {}};
    session.Start(); Until([&] { return session.View().ready; });
    session.ChooseLocale("ru");
    Until([&] { auto v = session.View(); return !v.downloads.empty() && v.downloads.front().phase == "progress"; });
    CHECK(session.View().locale == "en");
    session.Stop(); // Cold resume must retain the desired locale, not a UI flag.
  }
  desired_options.bytes_per_second = 0;
  std::atomic<bool> saw_old{}, saw_new{};
  {
    EditorUpdateSession session{desired_options, [&] {
      auto value = session.View();
      if (value.ready && value.locale == "en") saw_old = true;
      if (value.ready && value.locale == "ru") saw_new = true;
    }};
    session.Start();
    Until([&] { auto value = session.View(); return value.ready && value.locale == "ru"; });
    CHECK(saw_old && saw_new);
    session.Stop();
  }
  auto superseded = options;
  superseded.profile = root / "superseded";
  superseded.bytes_per_second = 1;
  {
    EditorUpdateSession session{superseded, {}};
    session.Start(); Until([&] { return session.View().ready; });
    session.ChooseLocale("ru");
    Until([&] { auto value = session.View(); return !value.downloads.empty() && value.downloads.front().phase == "progress"; });
    session.ChooseLocale("en");
    Until([&] { auto value = session.View(); return value.locale == "en" &&
        !value.downloads.empty() && value.downloads.front().phase == "idle"; });
    session.Stop();
  }
  superseded.bytes_per_second = 0;
  {
    EditorUpdateSession session{superseded, {}};
    session.Start(); Until([&] { return session.View().ready; });
    auto value = session.View();
    CHECK(value.locale == "en");
    CHECK(std::find(value.installed_locales.begin(), value.installed_locales.end(), "ru") == value.installed_locales.end());
    session.Stop();
  }
  // A sub-block durable offset survives Pause and process-like cold restart.
  EditorUpdateOptions slow{root / "slow-default", {}, store_root, {}, 0};
  CHECK(slow.bytes_per_second == 64);
  std::uint64_t durable_offset{};
  std::vector<std::uint8_t> english_supply; std::vector<std::string> english_text;
  Bytes source_bytes; CHECK(ReadFile(store / "ru.ats", source_bytes));
  ae::RamDomainStorage edit_store; ae::Domain edit_domain{edit_store};
  auto editing = CreateDocument(edit_domain);
  {
    EditorUpdateSession session{slow, {}};
    session.Start(); Until([&] { return session.View().ready; });
    english_supply=session.View().native_supply; english_text=session.View().text;
    session.ChooseLocale("ru");
    Until([&] { auto value = session.View(); for (auto const& item : value.downloads)
      if (item.key == LanguageId(0,"ru") && item.received > 0 && item.received < item.total) return true; return false; });
    auto edit = ReplaceEvent::ptr::Create(ae::CreateWith{edit_domain});
    CHECK(editing->PrepareReplace(*edit,0,0,"edited during resource transfer","owner")); editing->Commit(edit);
    CHECK(editing->TextUtf8() == "edited during resource transfer" && session.View().locale == "en");
    CHECK(session.View().native_supply==english_supply && session.View().text==english_text);
    session.Pause();
    Until([&] { auto value=session.View(); return !value.downloads.empty() && value.downloads.front().phase=="paused"; });
    for (auto const& item : session.View().downloads) if (item.key==LanguageId(0,"ru")) durable_offset=item.received;
    CHECK(durable_offset>0 && durable_offset<source_bytes.size() && durable_offset<kChunkSize);
    session.Stop();
  }
  {
    ae::RamDomainStorage user, local;
    CHECK(LoadUserStorageFile(user, slow.profile));
    CHECK(LoadUserStorageFile(local, slow.profile / "local"));
    constexpr ae::ObjId preferences_id{0x7e210001}, transfer_id{0x7e210002};
    CHECK(user.state.contains(preferences_id) && !local.state.contains(preferences_id));
    CHECK(local.state.contains(transfer_id) && !user.state.contains(transfer_id));
    for (auto raw_id : {0x7e230020U, 0x7e230021U, 0x7e230022U, 0x7e230023U}) {
      auto const id = ae::ObjId{raw_id};
      CHECK(!user.state.contains(id) && !local.state.contains(id));
      CHECK(!user.ReadObjectScope(id) && !local.ReadObjectScope(id));
    }
  }
  auto partial = Cache(slow.profile)/FileId(LanguageId(0,"ru")); partial += ".part";
  Bytes prefix; CHECK(ReadFile(partial,prefix) && prefix.size()>=durable_offset && prefix.size()<source_bytes.size());
  CHECK(std::equal(prefix.begin(),prefix.end(),source_bytes.begin()));
  {
    EditorUpdateSession session{slow,{}}; session.Start();
    Until([&] { auto value=session.View(); return value.ready && !value.downloads.empty(); });
    for (auto const& item : session.View().downloads) if (item.key==LanguageId(0,"ru")) CHECK(item.received>=durable_offset);
    session.Resume();
    Until([&] { auto value=session.View(); for(auto const& item:value.downloads)
      if(item.key==LanguageId(0,"ru"))CHECK(item.received>=durable_offset);
      return value.ready && value.locale=="ru"; });
    session.Stop();
  }
  Bytes complete; CHECK(ReadFile(Cache(slow.profile)/FileId(LanguageId(0,"ru")),complete) && complete==source_bytes);
  CHECK(editing->TextUtf8()=="edited during resource transfer");
  CHECK(root.is_absolute() && fs::canonical(root.parent_path()) == temp &&
        root.filename().string().starts_with("apptraverse-editor-update-"));
  fs::remove_all(root);
  std::cout << "PASS native resolver/download/prefetch/cold candidate/apply/ru+de; desired locale auto-switch after cold resume, old locale until ready, superseded choice stays canceled; independent native USER preserved\n";
}
