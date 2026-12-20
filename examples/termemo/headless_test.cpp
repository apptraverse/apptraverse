#include "model.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "apptraverse/distill.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/single_file_user_storage.h"

namespace {
using namespace apptraverse;
using namespace apptraverse::example::termemo;

void Check(bool condition, char const* explanation) {
  if (condition) return;
  std::fprintf(stderr, "Termemo headless: %s\n", explanation);
  std::abort();
}

class ScratchDirectory {
 public:
  ScratchDirectory() {
    auto const stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    auto const folder = std::filesystem::temp_directory_path();
    for (unsigned attempt = 0; attempt != 10; ++attempt) {
      auto candidate = folder / ("termemo-headless-" + std::to_string(stamp) + "-" + std::to_string(attempt));
      if (std::filesystem::create_directory(candidate)) {
        path = std::move(candidate);
        return;
      }
    }
    Check(false, "create private temporary directory");
  }

  ~ScratchDirectory() {
    std::error_code error;
    std::filesystem::remove_all(path, error);
  }

  std::filesystem::path path;
};

std::string Utf8(std::filesystem::path const& path) {
  auto const text = path.generic_u8string();
  return std::string{reinterpret_cast<char const*>(text.data()), text.size()};
}

template<class Work>
void Session(ae::RamDomainStorage& user, ae::RamDomainStorage& local,
             ae::RamDomainStorage& backing, bool publishes_update, Work work) {
  ApplicationModelRuntime runtime;
  ApplicationModelSessionHooks<CatalogState> hooks;
  hooks.prepare = [](CatalogState& state) { state.Prepare(); };
  hooks.persist = [](CatalogState& state) {
    auto const error = state.Finish();
    if (error != 0) return error;
    SaveDistilledRoot(state);
    return 0;
  };
  bool initial = false;
  bool update = false;
  auto published = [&](ApplicationPublicationKind kind) {
    auto bytes = runtime.TakePublishedCopy();
    Check(!bytes.empty(), "model publication contains a serialized graph");
    if (kind == ApplicationPublicationKind::Initial) {
      initial = true;
      runtime.Post([&](ae::Domain& model_domain) {
        auto held = model_domain.Find(kCatalogStateId);
        Check(static_cast<bool>(held), "model root loaded");
        work(*held.as<CatalogState>());
        if (!publishes_update) runtime.RequestStop();
      });
    } else {
      update = true;
      runtime.RequestStop();
    }
  };
  int const outcome = RunClientLocalApplicationModelSession(
      user, local, backing, std::set<ae::ObjId>{kCatalogStatePrefabId},
      kCatalogStateId, runtime, published, hooks);
  Check(outcome == 0 && initial && update == publishes_update, "model session lifecycle");
  Check(user.state.empty(), "LOCAL data must never leak into USER");
  Check(local.state.contains(kCatalogStateId), "LOCAL catalog layer saved");
  Check(!local.state.contains(kCatalogStatePrefabId), "constant Event prefab remains in BACKING");
}
}  // namespace

int main() {
  using namespace apptraverse;
  using namespace apptraverse::example::termemo;
  RegisterCatalogTypes();
  ae::RamDomainStorage backing;
  {
    ae::Domain domain{backing};
    auto state = CreateCatalogState(domain);
    SaveDistilledRoot(*state);
  }
  std::vector<std::uint8_t> supply_at_start;
  Check(SerializeUserStorage(backing, supply_at_start), "serialize authored BACKING");
  auto const backing_roots = CollectClientLocalRoots(backing);
  Check(backing_roots.contains(kCatalogStateId), "authored scope owns LOCAL");

  ScratchDirectory scratch;
  auto const workspace = scratch.path / "workspace";
  auto const profile = scratch.path / "profile";
  Check(std::filesystem::create_directory(workspace), "create workspace");
  Check(CreateFolder(workspace, "", "Developer tools").empty(), "create existing folder");
  auto command = CreateCommand(workspace, "Developer tools", "Build project", "cmake --build .", false);
  Check(static_cast<bool>(command), "create existing Markdown");
  auto const id = command.value->id;
  auto const folder = std::string{"folder:Developer tools"};

  ae::RamDomainStorage user;
  ae::RamDomainStorage local;
  Session(user, local, backing, true, [&](CatalogState& state) {
    Check(state.LocalValue().workspace.empty(), "fresh graph has explicit empty workspace");
    Check(state.ChangePrefab().is_valid() && !state.ChangePrefab().is_loaded(),
          "typed Event prefab initially lazy");
    state.SetMaximized(true);
    state.OpenWorkspace(Utf8(workspace));
    Check(state.LocalValue().maximized, "opening a workspace preserves window state");
    Check(state.View().rows.size() == 1, "new folder starts collapsed");
    state.Select(folder);
    Check(state.View().rows.size() == 2, "expand folder");
    state.Select(id);
    state.Scroll(id);
    Check(state.View().draft_text == "cmake --build .", "selection shows Markdown content");
    state.EditText("cmake --build . --parallel 2");
    Check(state.View().dirty && state.View().can_save, "edited command remains a draft");
    Check(state.View().top == id && state.View().selected == id, "stable selection and top-row anchor");
    Check(!state.ChangePrefab().is_loaded(), "instantiation preserves the original lazy link");
    auto files = ReadWorkspace(workspace);
    Check(files && files.value->commands.front().text == "cmake --build .", "draft leaves the external file unchanged");
    auto const local_before = state.LocalValue();
    Check(state.TryReplayFromBase() && state.LocalValue() == local_before, "compacted LOCAL replay restores view state");
  });
  Check(SaveUserStorageFile(local, profile), "write native LOCAL storage");

  // A different writer modifies the original file while the app is stopped.
  auto external = SaveCommand(workspace, *command.value, "Build from outside", "cmake --build out", true);
  Check(static_cast<bool>(external), "external file revision");

  ae::RamDomainStorage reopened;
  Check(LoadUserStorageFile(reopened, profile), "reload native LOCAL storage into a fresh domain");
  Session(user, reopened, backing, true, [&](CatalogState& state) {
    Check(state.View().workspace == Utf8(workspace), "workspace path restored");
    Check(state.View().selected == id && state.View().top == id, "selection and top row restored");
    Check(state.LocalValue().maximized, "window maximization restored");
    Check(state.View().rows.size() == 2, "open folders restored");
    Check(state.View().dirty && state.View().conflict && !state.View().can_save,
          "external change is marked as an unsavable conflict");
    Check(state.View().draft_text == "cmake --build . --parallel 2", "original draft survives external edit");
    state.Save();
    auto unchanged = ReadWorkspace(workspace);
    Check(unchanged && unchanged.value->commands.front().revision == external.value->revision,
          "saving stale draft cannot replace the external revision");
    std::string copied;
    state.on_copy = [&](std::string const& text) { copied = text; };
    state.Copy();
    Check(copied == "cmake --build . --parallel 2", "draft can be recovered as text");
    state.Discard();
    Check(state.View().draft_title == "Build from outside" && !state.View().dirty && state.View().pinned,
          "discard exposes the external revision");
    auto newer = SaveCommand(workspace, *external.value, "Build while open", "cmake --build out", true);
    Check(static_cast<bool>(newer), "live external edit");
    state.Refresh();
    Check(state.View().selected == id && state.View().top == id &&
          state.View().draft_title == "Build while open", "clean refresh follows stable file identity");
    state.Favorites(true);
    state.Filter("OUT");
    Check(state.View().rows.size() == 1 && state.View().rows.front().key == id,
          "case-insensitive content search within favorites");
    state.NewCommand();
    state.EditTitle("Configure");
    state.EditText("cmake -S . -B out");
    state.Save();
    Check(state.View().rows.size() == 3 && !state.View().dirty, "new command saved beneath its folder");
    state.TogglePin();
    Check(state.View().pinned, "favorite changes live in the external Markdown file");
    state.Filter("nothing to find");
    Check(state.View().rows.empty(), "filter hides nonmatches");
    state.Filter("");
    state.Delete();
    Check(state.View().rows.size() == 2 && state.View().selected.empty(), "delete uses the workspace model");
  });
  Check(SaveUserStorageFile(reopened, profile), "write refreshed LOCAL");

  ae::RamDomainStorage independent;
  ApplicationModelRuntime runtime;
  ApplicationModelSessionHooks<CatalogState> hooks;
  hooks.prepare = [](CatalogState& state) {
    state.Prepare();
    Check(state.View().workspace.empty() && state.View().rows.empty(),
          "independent profile does not inherit LOCAL from USER");
  };
  hooks.persist = [](CatalogState& state) { return state.Finish(); };
  auto const separated = RunClientLocalApplicationModelSession(
      user, independent, backing, std::set<ae::ObjId>{kCatalogStatePrefabId},
      kCatalogStateId, runtime, [&](ApplicationPublicationKind) {
        (void)runtime.TakePublishedCopy();
        runtime.RequestStop();
      }, hooks);
  Check(separated == 0, "independent profile opened");
  std::vector<std::uint8_t> supply_at_end;
  Check(SerializeUserStorage(backing, supply_at_end) && supply_at_start == supply_at_end,
        "BACKING remains byte-identical after both LOCAL sessions");
  std::puts("Termemo headless PASS. Native LOCAL, cold draft, external conflict, selection, search, favorites and replay.");
  return 0;
}
