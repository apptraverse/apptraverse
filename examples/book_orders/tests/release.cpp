#include "session.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <thread>

namespace {
using namespace book_orders;
using namespace std::chrono_literals;

constexpr int kInterrupted = 86;
constexpr std::string_view kReference = "INV-2026-0001";
constexpr std::string_view kOriginalNotes = "Signed edition";
constexpr std::string_view kUpdatedNotes = "Updated with the older client";
constexpr std::string_view kDraftNotes = "Черновик: подпись и чек";

[[noreturn]] void Fail(std::string_view message) {
  std::cerr << message << '\n';
  std::exit(1);
}

void Require(bool condition, char const* message) {
  if (!condition) Fail(message);
}

template<class Predicate>
View Wait(Session const& session, Predicate predicate, char const* stage) {
  auto const deadline = std::chrono::steady_clock::now() + 15s;
  View view;
  do {
    view = session.GetView();
    if (view.ready && predicate(view)) return view;
    std::this_thread::sleep_for(5ms);
  } while (std::chrono::steady_clock::now() < deadline);
  Fail(std::string(stage) + " did not publish. Session status: " + view.status);
}

Order OriginalOrder() {
  Order order;
  order.customer = "Анна Белова";
  order.email = "anna.belova@example.test";
  order.books = {"Северные огни", "The Silver Orchard"};
  order.platform = "Storefront";
  order.currency = "EUR";
  order.amountMinor = 6450;
  order.notes = kOriginalNotes;
  order.assignee = "Alex";
  return order;
}

std::string_view PhaseName(std::string_view phase) {
  if (phase == "seed") return "Seed Manager";
  if (phase == "upgrade") return "New Client";
  if (phase == "legacy-edit") return "Old Client";
  if (phase == "verify") return "Verification";
  Fail("Unknown release test phase");
}

void CheckOriginal(View const& view) {
  Require(view.version == BOOK_ORDERS_VERSION, "Wrong executable version");
  Require(view.orders.size() == 1, "Existing orders were lost or duplicated");
  Order const& order = view.orders.front();
  auto expected = OriginalOrder();
  Require(!order.id.empty() && order.createdAt > 0, "Missing persisted order identity or date");
  Require(order.customer == expected.customer && order.email == expected.email &&
          order.books == expected.books && order.platform == expected.platform &&
          order.currency == expected.currency && order.amountMinor == expected.amountMinor &&
          order.assignee == expected.assignee && !order.completed && order.completedAt == 0,
          "Existing order fields changed during release transitions");
  auto const created = std::ranges::find(view.history, Change::Created, &Activity::change);
  Require(created != view.history.end() && created->orderId == order.id &&
          created->author == "Seed Manager" && created->time == order.createdAt,
          "Original history was lost or changed");
}

void CheckDraft(View const& view) {
  auto const& settings = view.preferences;
  Require(settings.selected == view.orders.front().id && settings.draft.id == settings.selected &&
          settings.editing && settings.draft.notes == kDraftNotes && settings.field == "notes" &&
          settings.scroll == 176 && settings.selectionStart == 3 && settings.selectionEnd == 11 &&
          settings.search == "Белова" && settings.filter == Filter::Pending &&
          settings.sort == Sort::Customer && settings.language == Language::Russian &&
          settings.theme == Theme::Dark,
          "Cold restore lost the open order, draft, cursor, selection, or view preferences");
}

View Edit(Session& session, Order before, Order replacement, std::string_view author) {
  Command edit;
  edit.action = Action::Edit;
  edit.id = before.id;
  edit.before = std::move(before);
  edit.order = std::move(replacement);
  session.Submit(std::move(edit));
  return Wait(session, [&](View const& view) {
    return view.orders.size() == 1 && view.orders.front().lastAuthor == author && !view.preferences.editing;
  }, "edit");
}

void SeedAndInterrupt(Session& session, View const& fresh) {
  Require(fresh.orders.empty(), "The seed phase requires a fresh profile");
  Command create;
  create.action = Action::Create;
  create.order = OriginalOrder();
  create.order.reference = "V1 must ignore this value";
  session.Submit(std::move(create));
  auto created = Wait(session, [](View const& view) {
    return view.orders.size() == 1 && view.preferences.selected == view.orders.front().id;
  }, "initial order");
  CheckOriginal(created);
  Require(created.orders.front().reference.empty(), "V1 wrote the V2 field");

  auto settings = created.preferences;
  settings.editing = true;
  settings.draft = created.orders.front();
  settings.draft.notes = kDraftNotes;
  settings.field = "notes";
  settings.selectionStart = 3;
  settings.selectionEnd = 11;
  settings.scroll = 176;
  settings.search = "Белова";
  settings.filter = Filter::Pending;
  settings.sort = Sort::Customer;
  settings.language = Language::Russian;
  settings.theme = Theme::Dark;
  session.SavePreferences(std::move(settings));
  auto saved = Wait(session, [](View const& view) { return view.preferences.editing; }, "saved view preferences");
  CheckDraft(saved);
  std::cout << "V1 durably saved USER and LOCAL; exiting before Session::Stop" << std::endl;
  std::_Exit(kInterrupted);
}

void Upgrade(Session& session, View const& restored) {
  CheckOriginal(restored);
  CheckDraft(restored);
  auto const& before = restored.orders.front();
  Require(before.reference.empty() && before.notes == kOriginalNotes,
          "V1 profile default or unsaved draft was applied to the order incorrectly");
  auto order = before;
  order.reference = kReference;
  auto upgraded = Edit(session, before, order, "New Client");
  CheckOriginal(upgraded);
  Require(upgraded.orders.front().reference == kReference && upgraded.history.size() == 2,
          "V2 did not persist the new field and history");
}

void LegacyEdit(Session& session, View const& restored) {
  CheckOriginal(restored);
  Require(restored.history.size() == 2 && restored.history.front().author == "New Client",
          "V1 could not read the V2 profile history");
  auto before = restored.orders.front();
  auto replacement = before;
  before.reference.clear();
  replacement.reference.clear();
  replacement.notes = kUpdatedNotes;
  auto edited = Edit(session, before, replacement, "Old Client");
  CheckOriginal(edited);
  Require(edited.orders.front().notes == kUpdatedNotes && edited.history.size() == 3,
          "V1 could not edit a record from the V2 profile");
}

void Verify(View const& restored) {
  CheckOriginal(restored);
  auto const& order = restored.orders.front();
  Require(order.reference == kReference && order.notes == kUpdatedNotes && order.lastAuthor == "Old Client",
          "A backwards-compatible edit lost the new field or the older client's change");
  Require(restored.history.size() == 3 && restored.history[0].author == "Old Client" &&
          restored.history[1].author == "New Client" &&
          restored.history[0].orderId == order.id && restored.history[1].orderId == order.id &&
          restored.history[0].time > 0 && restored.history[1].time > 0,
          "The final profile did not retain both versioned edits and their authors");
}
}  // namespace

int main(int argc, char** argv) {
  Require(argc == 3, "Usage: release-test PROFILE PHASE");
  std::string_view phase = argv[2];
  auto name = PhaseName(phase);
  Require(BOOK_ORDERS_VERSION == ((phase == "seed" || phase == "legacy-edit") ? 1 : 2),
          "Wrong version selected for test phase");
  Options options;
  options.profile = argv[1];
  options.name = name;
  options.network = false;
  options.version = BOOK_ORDERS_VERSION;
  Session session(std::move(options));
  auto ready = Wait(session, [](View const&) { return true; }, "profile load");
  if (phase == "seed") SeedAndInterrupt(session, ready);
  else if (phase == "upgrade") Upgrade(session, ready);
  else if (phase == "legacy-edit") LegacyEdit(session, ready);
  else Verify(ready);
  session.Stop();
  std::cout << phase << " passed for version " << BOOK_ORDERS_VERSION << '\n';
}
