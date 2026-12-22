#pragma once

#include <string_view>

#include "apptraverse/object_clone.h"
#include "apptraverse/shared_node.h"
#include "session.h"

namespace book_orders::model {

struct StoredOrder : Order {
  // The final slot is reserved in V1. V2 interprets it as a reference.
  AE_REFLECT_MEMBERS(id, customer, email, books, platform, currency, notes,
                     assignee, lastAuthor, amountMinor, createdAt, completedAt,
                     completed, reference)
};

struct StoredMember : Member {
  AE_REFLECT_MEMBERS(endpoint, name, role)
};

struct StoredActivity : Activity {
  AE_REFLECT_MEMBERS(orderId, author, detail, time, change)
};

struct Completion {
  std::string order, customer, author;
  std::int64_t time{};
  AE_REFLECT_MEMBERS(order, customer, author, time)
};

enum class Mutation { Create, Edit, Delete, SetCompleted, SetOwner, Admit, LoadDemo };

class OrderEvent;

class Workspace : public apptraverse::NodeFor<Workspace, apptraverse::SharedNode> {
  APPTRAVERSE_NAMED_OBJECT("book_orders::Workspace", Workspace, apptraverse::SharedNode, 0)
 protected:
  Workspace() = default;
 public:
  explicit Workspace(ae::ObjProp prop) : NodeFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(owner), AE_MMBR(orders), AE_MMBR(removed),
                    AE_MMBR(members), AE_MMBR(history), AE_MMBR(completions),
                    AE_MMBR(demoLoaded))
  template <class D> void Load(ae::Version<0>, D& d) {
    d(base_, owner, orders, removed, members, history, completions, demoLoaded);
  }
  template <class D> void Save(ae::Version<0>, D& d) const {
    d(base_, owner, orders, removed, members, history, completions, demoLoaded);
  }
  bool CanApply(OrderEvent const& event) const;
  void Apply(OrderEvent const& event);
  StoredOrder const* FindOrder(std::string const& id) const;
  StoredMember const* FindMember(std::string const& endpoint) const;
  std::string owner;
  std::vector<StoredOrder> orders;
  std::vector<std::string> removed;
  std::vector<StoredMember> members;
  std::vector<StoredActivity> history;
  std::vector<Completion> completions;
  bool demoLoaded{};
};

class OrderEvent : public apptraverse::EventFor<Workspace, OrderEvent> {
  APPTRAVERSE_NAMED_OBJECT("book_orders::OrderEvent", OrderEvent, apptraverse::Event, 0)
 protected:
  OrderEvent() = default;
 public:
  explicit OrderEvent(ae::ObjProp prop) : EventFor{prop} {}
  AE_OBJECT_REFLECT(AE_MMBR(kind), AE_MMBR(fields), AE_MMBR(data), AE_MMBR(who),
                    AE_MMBR(name), AE_MMBR(time), AE_MMBR(role), AE_MMBR(link))
  template <class D> void Load(ae::Version<0>, D& d) {
    d(base_, kind, fields, data, who, name, time, role, link);
  }
  template <class D> void Save(ae::Version<0>, D& d) const {
    d(base_, kind, fields, data, who, name, time, role, link);
  }
  Mutation kind{};
  unsigned fields{};
  StoredOrder data;
  std::string who, name;
  std::int64_t time{};
  Role role{};
  apptraverse::SharedLinkDescriptor::ptr link;
};

template <class T>
typename T::ptr FromPrefab(ae::Domain& domain, ae::ObjId id) {
  auto prefab = T::ptr::Declare(ae::CreateWith{domain}.with_id(id));
  if (!prefab.Load()) return {};
  auto instance = apptraverse::CloneCanonicalRoot(domain, *prefab, domain,
      {.stable_origin = id, .stable_prefab_ids = {id}});
  return instance ? typename T::ptr{std::move(instance.root)} : typename T::ptr{};
}

inline constexpr ae::ObjId kUpdatePrefab{0x6200a101};
void RegisterModel();
void AuthorUpdate(ae::RamDomainStorage& backing);
Workspace::ptr CreateWorkspace(ae::Domain& domain);
apptraverse::SharedLinkDescriptor::ptr MakeLink(ae::Domain& domain, std::string endpoint);
bool PrepareUpdate(Workspace const& workspace, Command const& command, int version, OrderEvent& event);
std::vector<StoredOrder> DemoOrders(std::int64_t now, std::string const& author);
std::string IdText(ae::ObjId id);
ae::ObjId ParseId(std::string const& text);
bool IsEndpoint(std::string_view text);
bool IsName(std::string const& text);

}  // namespace book_orders::model
