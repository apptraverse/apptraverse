#include <array>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <set>

#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/ui/ui_presenters.h"
#include "runtime_ui_supply.h"

namespace demo = apptraverse::example::runtime_ui;
namespace ui = apptraverse::ui;

#define CHECK(condition)                                                  \
  do {                                                                    \
    if (!(condition)) {                                                   \
      std::cerr << "CHECK " #condition " line " << __LINE__ << '\n';      \
      std::exit(1);                                                       \
    }                                                                     \
  } while (false)

namespace {
const std::array kPrefabIds{ae::ObjId{demo::kRuntimeEventPrefabsId},
                            ae::ObjId{demo::kAddRuntimeItemEventPrefabId},
                            ae::ObjId{demo::kRemoveRuntimeItemEventPrefabId}};

demo::RuntimePresenterFactories Factories() {
  return {
      [](ae::Domain& domain) {
        return ui::UiDesktopWindowPresenter::ptr::Create(ae::CreateWith{domain});
      },
      [](ae::Domain& domain) {
        return ui::UiPushButtonPresenter::ptr::Create(ae::CreateWith{domain});
      }};
}

void RunSession(ae::RamDomainStorage& backing, ae::RamDomainStorage& user,
                ae::RamDomainStorage& local,
                std::function<void(demo::RuntimeApplication&)> inspect) {
  apptraverse::ApplicationModelRuntime runtime;
  apptraverse::ApplicationModelSessionHooks<demo::RuntimeApplication> hooks;
  hooks.prepare = [&](auto& app) {
    demo::PrepareRuntimeUi(app, Factories());
    app.SetJournalCompactionBlocked(true);
    inspect(app);
  };
  hooks.persist = [](auto& app) {
    ae::DomainGraph graph{app.domain};
    auto root = demo::RuntimeApplication::ptr::MakeFromThis(&app);
    return graph.SaveRoot(root.cached(), root.id()).IsErr() ? 1 : 0;
  };
  auto const result = apptraverse::RunClientLocalApplicationModelSession(
      user, local, backing, demo::RuntimeUiSupplyConstants(backing),
      demo::RuntimeApplicationId(), runtime,
      [&](auto) {
        CHECK(!runtime.TakePublishedCopyForUiApply().empty());
        runtime.NotifyPublicationConsumed();
        runtime.RequestStop();
      },
      hooks);
  CHECK(result == 0);
}

void CheckOccurrence(demo::RuntimeApplication const& app, ae::ObjId origin,
                     std::uint32_t class_id, std::set<ae::ObjId>& seen) {
  CHECK(!app.journal.empty());
  auto const& event = app.journal.back().event;
  CHECK(event->GetClassId() == class_id);
  CHECK(event.id() != origin && event->origin_id() == origin);
  CHECK(!event->object_scope().is_constant);
  CHECK(event->object_scope() == app.object_scope());
  CHECK(seen.insert(event.id()).second);
  for (auto id : kPrefabIds) CHECK(!app.domain->Find(id));
}

void CheckDynamicSupply() {
  ae::RamDomainStorage backing, user, local, other_local;
  demo::MakeRuntimeUiSupply(backing, true, Factories());
  auto const backing_before = backing.state;
  auto const scopes_before = backing.object_scopes;
  auto const constants = demo::RuntimeUiSupplyConstants(backing);
  CHECK(constants.size() == kPrefabIds.size() + 1);
  for (auto id : kPrefabIds) CHECK(constants.contains(id));

  std::set<ae::ObjId> occurrences;
  ae::ObjId retained_item;
  ae::ObjId device;
  RunSession(backing, user, local, [&](auto& app) {
    for (auto id : kPrefabIds) CHECK(!app.domain->Find(id));
    {
      auto ref = demo::DeclareRuntimeEventPrefabs(*app.domain);
      CHECK(!ref.is_loaded());
      auto prefabs = ref.Load();
      CHECK(prefabs && prefabs->object_scope().is_constant);
      CHECK(prefabs->add.id() == kPrefabIds[1] && !prefabs->add.is_loaded());
      CHECK(prefabs->remove.id() == kPrefabIds[2] && !prefabs->remove.is_loaded());
    }

    CHECK(app.items.size() == 1);
    auto const initial_item = app.items.front().id();
    app.AddItem();
    CheckOccurrence(app, kPrefabIds[1], demo::AddRuntimeItemEvent::kClassId,
                    occurrences);
    CHECK(app.items.size() == 2);
    retained_item = app.items.back().id();
    app.RemoveItem(initial_item);
    CheckOccurrence(app, kPrefabIds[2], demo::RemoveRuntimeItemEvent::kClassId,
                    occurrences);
    auto const generation = app.Generation();
    app.RemoveItem(initial_item);
    CHECK(app.Generation() == generation && app.journal.size() == 2);
    app.ReplayFromBase();
    CHECK(app.items.size() == 1 && app.items.front().id() == retained_item);
    CHECK(app.window->layout_state->EffectiveRoot().children.size() == 2);

    device = app.window->device_state.id();
    app.window->device_state->SetAppearance({ui::UiThemeMode::kDark, true});
  });
  CHECK(user.state.contains(demo::RuntimeApplicationId()));
  CHECK(!user.state.contains(device) && local.state.contains(device));
  for (auto id : occurrences) {
    CHECK(user.state.contains(id) && !local.state.contains(id));
  }
  auto transferred_user = user;
  RunSession(backing, transferred_user, other_local, [&](auto& app) {
    CHECK(app.items.size() == 1 && app.items.front().id() == retained_item);
    CHECK(!app.window->device_state->appearance.soften_dark);
    CHECK(app.journal.size() == 2);
    for (auto const& record : app.journal) {
      CHECK(occurrences.contains(record.event.id()));
    }
    app.AddItem();
    CheckOccurrence(app, kPrefabIds[1], demo::AddRuntimeItemEvent::kClassId,
                    occurrences);
    CHECK(app.items.size() == 2 && app.items.back()->number == 3);
  });
  for (auto id : kPrefabIds) {
    CHECK(!user.state.contains(id) && !local.state.contains(id));
    CHECK(!transferred_user.state.contains(id) && !other_local.state.contains(id));
  }
  CHECK(backing.state == backing_before && backing.object_scopes == scopes_before);
}
}  // namespace

int main() {
  apptraverse::EnsureCoreObjectRegistration();
  ui::EnsureUiPresenterRegistration();
  demo::EnsureRuntimeUiRegistration();
  ae::RamDomainStorage main_window_backing;
  demo::MakeRuntimeUiSupply(main_window_backing, false, Factories());
  CHECK(demo::RuntimeUiSupplyConstants(main_window_backing).size() == 1);
  for (auto id : kPrefabIds) CHECK(!main_window_backing.state.contains(id));
  CheckDynamicSupply();
  std::cout << "PASS Runtime UI typed event prefabs, cold USER and separate LOCAL\n";
}
