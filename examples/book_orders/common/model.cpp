#include "model.h"

#include <algorithm>
#include <charconv>

#include "apptraverse/distill.h"
#include "apptraverse/runtime_node.h"

namespace book_orders::model {
namespace {
using namespace apptraverse;

constexpr unsigned Customer = 1, Email = 2, Books = 4, Platform = 8, Price = 16,
                   Notes = 32, Assignee = 64, Reference = 128;
constexpr unsigned Required = Customer | Email | Books | Platform | Price | Notes | Assignee;
constexpr unsigned All = Required | Reference;

bool Text(std::string_view value, std::size_t limit, bool optional = false) {
  return value.size() <= limit && value.find('\0') == value.npos &&
      ((optional && value.empty()) || value.find_first_not_of(" \r\n\t") != value.npos);
}

bool ValidEmail(std::string_view value) {
  auto at = value.find('@');
  return Text(value, 254) && value.find_first_of(" \r\n\t") == value.npos &&
      at > 0 && at < value.size() - 1 && value.find('@', at + 1) == value.npos;
}

bool ValidData(Order const& data, unsigned fields) {
  return fields != 0 && !(fields & ~All) &&
      (!(fields & Customer) || Text(data.customer, 160)) &&
      (!(fields & Email) || ValidEmail(data.email)) &&
      (!(fields & Books) || (!data.books.empty() && data.books.size() <= 24 &&
          std::ranges::all_of(data.books, [](auto const& title) { return Text(title, 240); }))) &&
      (!(fields & Platform) || Text(data.platform, 100)) &&
      (!(fields & Price) || (data.amountMinor >= 0 && data.amountMinor <= 99999999999 &&
          data.currency.size() == 3 && std::ranges::all_of(data.currency,
              [](char c) { return c >= 'A' && c <= 'Z'; }))) &&
      (!(fields & Notes) || Text(data.notes, 4000, true)) &&
      (!(fields & Assignee) || Text(data.assignee, 120, true)) &&
      (!(fields & Reference) || Text(data.reference, 160, true));
}

template <class Orders>
auto Find(Orders& orders, std::string const& id) {
  return std::ranges::find(orders, id, &StoredOrder::id);
}

void ApplyFields(Order& order, Order const& data, unsigned fields) {
  if (fields & Customer) order.customer = data.customer;
  if (fields & Email) order.email = data.email;
  if (fields & Books) order.books = data.books;
  if (fields & Platform) order.platform = data.platform;
  if (fields & Price) {
    order.amountMinor = data.amountMinor;
    order.currency = data.currency;
  }
  if (fields & Notes) order.notes = data.notes;
  if (fields & Assignee) order.assignee = data.assignee;
  if (fields & Reference) order.reference = data.reference;
}

unsigned ChangedFields(Order const& before, Order const& after, int version) {
  unsigned fields = 0;
  if (before.customer != after.customer) fields |= Customer;
  if (before.email != after.email) fields |= Email;
  if (before.books != after.books) fields |= Books;
  if (before.platform != after.platform) fields |= Platform;
  if (before.amountMinor != after.amountMinor || before.currency != after.currency) fields |= Price;
  if (before.notes != after.notes) fields |= Notes;
  if (before.assignee != after.assignee) fields |= Assignee;
  if (version >= 2 && before.reference != after.reference) fields |= Reference;
  return fields;
}
}  // namespace

APPTRAVERSE_REGISTER(Workspace);
APPTRAVERSE_REGISTER(OrderEvent);

void RegisterModel() {
  apptraverse::EnsureCoreObjectRegistration();
  apptraverse::EnsureSharedNodeRegistration();
  (void)g_apptraverse_registrar_Workspace;
  (void)g_apptraverse_registrar_OrderEvent;
}

void AuthorUpdate(ae::RamDomainStorage& backing) {
  ae::Domain author{backing};
  auto event = OrderEvent::ptr::Create(ae::CreateWith{author}.with_id(kUpdatePrefab));
  event->kind = Mutation::Create;
  event->fields = 0;
  event->data = {};
  event->who.clear();
  event->name.clear();
  event->time = 0;
  event->role = Role::Employee;
  event->link = {};
  event->SetObjectScope(ae::ObjectScope{kUpdatePrefab, {}, true});
  apptraverse::SaveDistilledRoot(*event);
}

Workspace::ptr CreateWorkspace(ae::Domain& domain) {
  auto workspace = Workspace::ptr::Create(ae::CreateWith{domain});
  workspace->owner.clear();
  workspace->orders.clear();
  workspace->removed.clear();
  workspace->members.clear();
  workspace->history.clear();
  workspace->completions.clear();
  workspace->links.clear();
  workspace->local_state = {};
  workspace->demoLoaded = false;
  workspace->SetJournalCompactionBlocked(false);
  apptraverse::InitializeRuntimeNode(*workspace);
  workspace->SetImmediateEventCompaction(true);
  return workspace;
}

apptraverse::SharedLinkDescriptor::ptr MakeLink(ae::Domain& domain, std::string endpoint) {
  auto link = apptraverse::SharedLinkDescriptor::ptr::Create(ae::CreateWith{domain});
  link->endpoint_uid = std::move(endpoint);
  link->local_transport = {};
  apptraverse::InitializeRuntimeNode(*link);
  return link;
}

StoredOrder const* Workspace::FindOrder(std::string const& id) const {
  auto found = Find(orders, id);
  return found == orders.end() ? nullptr : &*found;
}

StoredMember const* Workspace::FindMember(std::string const& endpoint) const {
  auto found = std::ranges::find(members, endpoint, &StoredMember::endpoint);
  return found == members.end() ? nullptr : &*found;
}

bool Workspace::CanApply(OrderEvent const& event) const {
  if (event.time <= 0 || !IsName(event.name)) return false;
  if (event.kind == Mutation::SetOwner)
    return owner.empty() && event.link && IsEndpoint(event.link->endpoint_uid) &&
        event.link->endpoint_uid == event.who;
  auto member = FindMember(event.who);
  if (owner.empty() ? !event.who.empty() : member == nullptr) return false;
  auto role = member ? member->role : Role::Manager;
  if (event.kind != Mutation::Admit && event.link.is_valid()) return false;
  switch (event.kind) {
    case Mutation::Create:
      return event.data.id == IdText(event.obj_id) && (event.fields & Required) == Required &&
          ValidData(event.data, event.fields);
    case Mutation::Edit:
      return Text(event.data.id, 32) && ValidData(event.data, event.fields);
    case Mutation::SetCompleted:
      return Text(event.data.id, 32);
    case Mutation::Delete:
      return role == Role::Manager && Text(event.data.id, 32);
    case Mutation::Admit:
      return !owner.empty() && owner == event.who && event.link &&
          IsEndpoint(event.link->endpoint_uid) && event.link->endpoint_uid != owner &&
          (event.role == Role::Employee || event.role == Role::Manager);
    case Mutation::LoadDemo:
      return role == Role::Manager;
    case Mutation::SetOwner:
      break;
  }
  return false;
}

void Workspace::Apply(OrderEvent const& event) {
  auto member = FindMember(event.who);
  std::string const author = member ? member->name : event.name;
  auto log = [&](Change change, std::string const& id, std::string const& detail) {
    history.push_back({Activity{id, author, detail, event.time, change}});
  };
  switch (event.kind) {
    case Mutation::SetOwner:
      owner = event.who;
      links.push_back(event.link);
      members.push_back({Member{owner, event.name, Role::Manager}});
      NoteMaterializedChange();
      return;
    case Mutation::Admit: {
      auto const& uid = event.link->endpoint_uid;
      if (FindMember(uid)) return;
      links.push_back(event.link);
      members.push_back({Member{uid, event.name, event.role}});
      log(Change::Invited, {}, event.name);
      NoteMaterializedChange();
      return;
    }
    case Mutation::LoadDemo:
      if (!demoLoaded) {
        for (auto& order : DemoOrders(event.time, author)) {
          log(Change::Created, order.id, order.customer);
          orders.push_back(std::move(order));
        }
        demoLoaded = true;
        NoteMaterializedChange();
      }
      return;
    default:
      break;
  }

  auto const& id = event.data.id;
  auto found = Find(orders, id);
  if (event.kind == Mutation::Create) {
    if (found != orders.end() || std::ranges::find(removed, id) != removed.end()) return;
    StoredOrder order{};
    order.id = id;
    order.createdAt = event.time;
    order.lastAuthor = author;
    ApplyFields(order, event.data, event.fields);
    log(Change::Created, id, order.customer);
    orders.push_back(std::move(order));
    NoteMaterializedChange();
  } else if (found != orders.end()) {
    switch (event.kind) {
      case Mutation::Edit:
        ApplyFields(*found, event.data, event.fields);
        found->lastAuthor = author;
        log(Change::Edited, id, found->customer);
        break;
      case Mutation::Delete:
        log(Change::Deleted, id, found->customer);
        removed.push_back(id);
        orders.erase(found);
        break;
      case Mutation::SetCompleted:
        if (found->completed == event.data.completed) return;
        found->completed = event.data.completed;
        found->completedAt = found->completed ? event.time : 0;
        found->lastAuthor = author;
        log(found->completed ? Change::Completed : Change::Reopened, id, found->customer);
        if (found->completed && std::ranges::find(completions, id, &Completion::order) == completions.end())
          completions.push_back({id, found->customer, author, event.time});
        break;
      default:
        return;
    }
    NoteMaterializedChange();
  }
}

bool PrepareUpdate(Workspace const& workspace, Command const& command, int version, OrderEvent& event) {
  std::string const& id = command.id.empty() ? command.order.id : command.id;
  auto current = workspace.FindOrder(id);
  switch (command.action) {
    case Action::Create:
      event.kind = Mutation::Create;
      event.fields = version >= 2 ? All : Required;
      ApplyFields(event.data, command.order, event.fields);
      event.data.id = IdText(event.obj_id);
      return true;
    case Action::Edit:
      if (!current) return false;
      event.kind = Mutation::Edit;
      event.fields = ChangedFields(command.before.id == id ? command.before : *current, command.order, version);
      ApplyFields(event.data, command.order, event.fields);
      event.data.id = id;
      return true;
    case Action::Delete:
      event.kind = Mutation::Delete;
      event.data.id = id;
      return current != nullptr;
    case Action::SetCompleted:
      event.kind = Mutation::SetCompleted;
      event.data.id = id;
      event.data.completed = command.completed;
      return current && current->completed != command.completed;
    case Action::LoadDemo:
      event.kind = Mutation::LoadDemo;
      return !workspace.demoLoaded;
    default:
      return false;
  }
}

std::string IdText(ae::ObjId id) { return std::to_string(id.id()); }

ae::ObjId ParseId(std::string const& text) {
  ae::ObjId::Type value{};
  auto end = text.data() + text.size();
  auto parsed = std::from_chars(text.data(), end, value);
  return parsed.ec == std::errc{} && parsed.ptr == end ? ae::ObjId{value} : ae::ObjId{};
}

bool IsEndpoint(std::string_view text) {
  if (text.size() != 36) return false;
  for (std::size_t i = 0; i < text.size(); ++i) {
    char const c = text[i];
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (c != '-') return false;
    } else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
      return false;
    }
  }
  return true;
}

bool IsName(std::string const& text) {
  return Text(text, 120) && text.find_first_of("\r\n") == text.npos;
}

}  // namespace book_orders::model
