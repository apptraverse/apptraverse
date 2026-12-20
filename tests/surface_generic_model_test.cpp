#include <cstdlib>
#include <iostream>
#include "apptraverse/application_model_session.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/distill.h"
#include "apptraverse/object_macros.h"
#include "apptraverse/model_object_proxy.h"
#include "apptraverse/single_file_user_storage.h"
#include "apptraverse/ui/ui_presented_window_lifecycle.h"
#include "surface_ui_session.h"
namespace demo = apptraverse::example::surface_ui;
#define CHECK(x) do { if (!(x)) { std::cerr << "CHECK " #x " line " << __LINE__ << '\n'; std::exit(1); } } while (false)
demo::SurfaceFactories Factories() {
  return {[](ae::Domain& d) { return apptraverse::ui::UiDesktopWindowPresenter::ptr::Create(ae::CreateWith{d}); },
    [](ae::Domain& d) { return apptraverse::ui::UiPushButtonPresenter::ptr::Create(ae::CreateWith{d}); }};
}
void Session(ae::RamDomainStorage& backing, ae::RamDomainStorage& user, ae::RamDomainStorage& local,
             std::function<void(demo::SurfaceApplication&)> prepare) {
  apptraverse::ApplicationModelRuntime runtime;
  apptraverse::ApplicationModelSessionHooks<demo::SurfaceApplication> hooks;
  hooks.prepare = [&](auto& app) { demo::PrepareSurfaceUi(app, Factories()); prepare(app); };
  hooks.persist = demo::SaveSurfaceUi;
  auto result = apptraverse::RunClientLocalApplicationModelSession(user, local, backing,
      demo::SurfaceSupplyConstants(backing), demo::ApplicationId(), runtime, [&](auto) {
        auto bytes = runtime.TakePublishedCopyForUiApply();
        CHECK(!bytes.empty());
        runtime.NotifyPublicationConsumed();
        runtime.RequestStop();
      }, hooks);
  CHECK(result == 0);
}
void CheckTypedEventPrefabs(bool v1) {
  ae::RamDomainStorage backing, user, local;
  demo::MakeSurfaceSupply(backing, Factories(), v1);
  auto const backing_before = backing.state;
  auto const scopes_before = backing.object_scopes;
  auto const constants = demo::SurfaceSupplyConstants(backing);
  std::vector<std::uint32_t> const prefab_ids{demo::kSurfaceEventPrefabsId,
      demo::kSurfaceAddEventPrefabId, demo::kSurfaceRemoveEventPrefabId,
      demo::kSurfaceSelectEventPrefabId, demo::kSurfaceOrderEventPrefabId};
  for (auto id : prefab_ids) CHECK(constants.contains(ae::ObjId{id}));
  apptraverse::ClientLocalDomainStorage routed{user, local, backing,
      apptraverse::CollectClientLocalRoots(backing)};
  apptraverse::OverlayDomainStorage overlay{routed, backing, constants};
  ae::Domain domain{overlay};
  auto app = apptraverse::LoadApplication<demo::SurfaceApplication>(domain, demo::ApplicationId());
  CHECK(app->object_scope().root_id == app.id());
  CHECK(app->event_prefabs.id() == ae::ObjId{demo::kSurfaceEventPrefabsId});
  CHECK(!app->event_prefabs.is_loaded());
  {
    auto bundle = app->event_prefabs;
    auto loaded = bundle.Load();
    CHECK(loaded);
    CHECK(loaded->add.is_valid() && !loaded->add.is_loaded());
    CHECK(loaded->remove.is_valid() && !loaded->remove.is_loaded());
    CHECK(loaded->select.is_valid() && !loaded->select.is_loaded());
    CHECK(loaded->order.is_valid() && !loaded->order.is_loaded());
  }
  demo::PrepareSurfaceUi(*app, Factories());
  app->SetImmediateEventCompaction(false);
  app->SetJournalCompactionBlocked(true);
  app->SetJournalRetentionPolicy({});
  auto& presentation = *app->presentation;
  presentation.SetImmediateEventCompaction(false);
  presentation.SetJournalCompactionBlocked(true);
  presentation.SetJournalRetentionPolicy({});
  std::set<ae::ObjId> occurrence_ids;
  auto check_occurrence = [&](apptraverse::Node const& owner, std::uint32_t origin,
                              std::uint32_t class_id) {
    CHECK(!owner.journal.empty());
    auto const& event = owner.journal.back().event;
    CHECK(event->GetClassId() == class_id);
    CHECK(event.id() != ae::ObjId{origin} && event->origin_id() == ae::ObjId{origin});
    CHECK(!event->object_scope().is_constant);
    CHECK(event->object_scope().root_id == owner.obj_id);
    CHECK(occurrence_ids.insert(event.id()).second);
    CHECK(!app->event_prefabs.is_loaded());
    for (auto id : prefab_ids) CHECK(!domain.Find(ae::ObjId{id}));
    CHECK(backing.state == backing_before && backing.object_scopes == scopes_before);
  };
  auto first = app->windows.front().id();
  app->Add();
  auto second = app->windows.back().id();
  check_occurrence(*app, demo::kSurfaceAddEventPrefabId, demo::AddSurfaceUiEvent::kClassId);
  CHECK(app->windows.back()->presenter->title->Resolve(0) == (v1 ? "Surface 2 [s2]" : "Surface 2"));
  app->Select(first);
  check_occurrence(presentation, demo::kSurfaceSelectEventPrefabId, demo::SelectSurfaceUiEvent::kClassId);
  app->SetOrder({first.id(), second.id()});
  check_occurrence(presentation, demo::kSurfaceOrderEventPrefabId, demo::OrderSurfaceUiEvent::kClassId);
  app->Remove(second);
  check_occurrence(*app, demo::kSurfaceRemoveEventPrefabId, demo::RemoveSurfaceUiEvent::kClassId);
  app->ReplayFromBase();
  presentation.ReplayFromBase();
  CHECK(app->windows.size() == 1 && app->windows.front().id() == first &&
      app->ActiveWindow() == first && app->WindowOrder() == std::vector<ae::ObjId>{first});
  CHECK(app->journal.size() == 2 && presentation.journal.size() == 5);
  CHECK(demo::SaveSurfaceUi(*app) == 0);
  CHECK(!user.state.contains(presentation.obj_id) && local.state.contains(presentation.obj_id));
  for (auto const& record : app->journal) {
    CHECK(user.state.contains(record.event.id()) && !local.state.contains(record.event.id()));
  }
  for (auto const& record : presentation.journal) {
    CHECK(local.state.contains(record.event.id()) && !user.state.contains(record.event.id()));
  }
  ae::Domain cold_domain{overlay};
  auto cold = apptraverse::LoadApplication<demo::SurfaceApplication>(cold_domain, demo::ApplicationId());
  CHECK(cold->object_scope().root_id == cold.id());
  CHECK(cold->windows.size() == 1 && !cold->event_prefabs.is_loaded());
  demo::PrepareSurfaceUi(*cold, Factories());
  cold->Add();
  CHECK(cold->windows.size() == 2 && !cold->event_prefabs.is_loaded());
  CHECK(backing.state == backing_before && backing.object_scopes == scopes_before);
  for (auto id : prefab_ids) {
    CHECK(!user.state.contains(ae::ObjId{id}));
    CHECK(!local.state.contains(ae::ObjId{id}));
  }
}

std::vector<std::uint8_t> Archive(ae::RamDomainStorage const& storage) {
  std::vector<std::uint8_t> bytes;
  CHECK(apptraverse::SerializeUserStorage(storage, bytes));
  return bytes;
}

void CheckUserTransferPreservesDevicePresentation() {
  ae::RamDomainStorage backing, source_user, source_local, recipient_user, recipient_local;
  demo::MakeSurfaceSupply(backing, Factories(), false);
  ae::ObjId first, second, third;
  Session(backing, source_user, source_local, [&](auto& app) {
    first = app.windows.front().id();
    app.Add();
    second = app.windows.back().id();
    CHECK(app.ActiveWindow() == second);
  });

  auto const original_user = Archive(source_user);
  CHECK(apptraverse::DeserializeUserStorage(recipient_user, original_user));
  Session(backing, recipient_user, recipient_local, [&](auto& app) {
    app.Select(second);
    app.SetOrder({first.id(), second.id()});
    app.resources.device->SetAppearance({apptraverse::ui::UiThemeMode::kLight, false});
  });
  CHECK(Archive(recipient_user) == original_user);
  auto const saved_recipient_local = Archive(recipient_local);

  Session(backing, source_user, source_local, [&](auto& app) {
    app.Add();
    third = app.windows.back().id();
    CHECK(app.ActiveWindow() == third);
    CHECK(app.WindowOrder() == (std::vector{third, second, first}));
  });
  auto const transferred_user = Archive(source_user);
  CHECK(apptraverse::DeserializeUserStorage(recipient_user, transferred_user));
  Session(backing, recipient_user, recipient_local, [&](auto& app) {
    CHECK(app.windows.size() == 3 && app.windows.back().id() == third);
    CHECK(app.ActiveWindow() == second);
    CHECK(app.WindowOrder() == (std::vector{first, second, third}));
    CHECK(app.resources.device->appearance.theme == apptraverse::ui::UiThemeMode::kLight);
  });
  CHECK(Archive(recipient_local) == saved_recipient_local);

  ae::RamDomainStorage smaller_user;
  Session(backing, smaller_user, recipient_local, [&](auto& app) {
    CHECK(app.ActiveWindow() == first && app.WindowOrder() == std::vector{first});
  });
  CHECK(Archive(recipient_local) == saved_recipient_local);
  Session(backing, recipient_user, recipient_local, [&](auto& app) {
    CHECK(app.ActiveWindow() == second && app.WindowOrder() == (std::vector{first, second, third}));
  });
}

int main() {
  apptraverse::EnsureCoreObjectRegistration();
  apptraverse::ui::EnsureUiPresenterRegistration();
  demo::EnsureSurfaceUiRegistration();
  CheckTypedEventPrefabs(false);
  CheckTypedEventPrefabs(true);
  CheckUserTransferPreservesDevicePresentation();
  {
    ae::RamDomainStorage scratch;
    ae::Domain domain{scratch};
    auto app = demo::BuildSurfaceUi(domain, Factories(), false);
    apptraverse::PendingDirtyNodes notifications;
    app->SetImmediateEventCompaction(true);
    notifications.Subscribe(*app);
    app->Add();
    auto window = app->windows.back();
    CHECK(window->HasMaterializedChangeNotifier() && window->HasImmediateEventCompaction());
    CHECK(window->layout_state->HasMaterializedChangeNotifier());
    CHECK(window->presenter->title->HasMaterializedChangeNotifier());
    for (auto const& action : window->actions) CHECK(action->HasMaterializedChangeNotifier() && action->HasImmediateEventCompaction());
    std::vector<apptraverse::ModelObjectProxy::ModelWork> queued;
    apptraverse::ModelObjectProxy proxy{[&](auto work) { queued.push_back(std::move(work)); }};
    window->actions[1]->QueueClickFromUi(proxy);
    window->actions[1]->QueueClickFromUi(proxy);
    auto first_id = app->windows.front().id();
    window = {};
    queued[0](domain);
    auto generation = app->Generation();
    queued[1](domain);
    CHECK(app->windows.size() == 1 && app->windows.front().id() == first_id && app->Generation() == generation);
    notifications.ClearAllSubscribedNotifiers(domain);
  }
  ae::RamDomainStorage backing, independent, user, local;
  demo::MakeSurfaceSupply(backing, Factories(), false);
  demo::MakeSurfaceSupply(independent, Factories(), false);
  CHECK(backing.state == independent.state);
  CHECK(backing.object_scopes == independent.object_scopes);
  ae::ObjId retained, removed, definition, device;
  Session(backing, user, local, [&](auto& app) {
    CHECK(app.windows.size() == 1 && app.windows[0]->number == 1);
    definition = app.resources.definition.id(); device = app.resources.device.id();
    auto action = app.windows[0]->actions[0];
    auto action_owner = action->application.id();
    auto action_window = action->window_id;
    auto set_enabled = [&](bool enabled) {
      auto event = apptraverse::ui::SetUiPushButtonEnabledEvent::ptr::Create(ae::CreateWith{*app.domain});
      event->enabled = enabled;
      action->Commit(event);
    };
    set_enabled(false);
    action->ReplayFromBase();
    CHECK(action->application.id() == action_owner && action->role == 1001 && action->window_id == action_window && !action->enabled());
    CHECK(&*action->application == &app);
    set_enabled(true);
    action->CompactJournal(apptraverse::SystemUtcMicros());
    CHECK(action->application.id() == action_owner && action->role == 1001 && action->enabled());
    app.Add(); auto second = app.windows[1]; retained = second.id();
    app.Add(); auto third = app.windows[2]; removed = third.id();
    auto first = app.windows[0];
    app.Remove(removed);
    CHECK(app.windows.size() == 2 && app.windows[0].id() == first.id() && app.windows[1].id() == retained);
    auto generation = app.Generation();
    app.Remove(removed); app.Select(removed);
    CHECK(app.Generation() == generation);
    app.SetOrder({retained.id(), first.id().id(), retained.id()});
    CHECK(app.WindowOrder() == (std::vector{retained, first.id()}));
    app.Select(retained);
    app.SwitchLanguage();
    CHECK(app.resources.locale->language_index() == 1);
    CHECK(second->presenter->title->Resolve(1) == "Поверхность 2");
    auto edit = apptraverse::ui::SetUiLocalizationSlotUtf8Event::ptr::Create(ae::CreateWith{*app.domain});
    edit->slot_index = 1; edit->utf8 = "Моя кнопка";
    app.resources.add_label->Commit(edit);
    CHECK(app.windows[0]->actions[0]->label->Resolve(1) == "Моя кнопка");
    auto layout = second->layout_state->EffectiveRoot(); layout.padding = 44;
    second->layout_state->SetOverride(layout);
    app.resources.device->SetAppearance({apptraverse::ui::UiThemeMode::kDark, true});
    // Replay adopts the prepared window identities; native factories are not
    // called by Apply, and the device presentation stays on its own model.
    auto ids = app.WindowOrder();
    app.ReplayFromBase();
    CHECK(app.windows.size() == 2 && app.windows[1].id() == retained &&
        app.ActiveWindow() == retained && app.WindowOrder() == ids);
  });
  CHECK(user.state.find(device) == user.state.end());
  CHECK(local.state.find(device) != local.state.end());
  CHECK(user.state.find(definition) == user.state.end());
  // A compatible supply revision changes an immutable default at the same ID.
  {
    ae::Domain d{backing};
    auto value = apptraverse::ui::UiLayoutDefinition::ptr::Declare(ae::CreateWith{d}.with_id(definition));
    value.Load(); value->root.padding = 24; value.Save();
  }
  Session(backing, user, local, [&](auto& app) {
    CHECK(app.windows.size() == 2 && app.windows[1].id() == retained);
    CHECK(app.resources.locale->language_index() == 1);
    CHECK(app.resources.add_label->Resolve(1) == "Моя кнопка");
    CHECK(app.resources.device->appearance.soften_dark);
    auto layout = app.windows[1]->layout_state;
    CHECK(layout->EffectiveRoot().padding == 44);
    layout->ClearOverride();
    CHECK(layout->EffectiveRoot().padding == 24);
    CHECK(app.windows[0]->layout_state->EffectiveRoot().padding == 24);
  });
  std::cout << "PASS Surface S0 model: deterministic supply, topology/replay/stale removal, current/order, custom RU label, separate LOCAL and compatible default/override\n";
}
