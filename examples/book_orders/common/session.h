#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace apptraverse { struct ConnectionAdapters; }

namespace book_orders {

enum class Role { Employee, Manager };
enum class Theme { Light, Dark };
enum class Language { English, Russian };
enum class Filter { All, Pending, Completed };
enum class Sort { Newest, Oldest, Customer, Amount };
enum class Change { Created, Edited, Completed, Reopened, Deleted, Invited };

struct Order {
  std::string id, customer, email;
  std::vector<std::string> books;
  std::string platform, currency, notes, assignee, lastAuthor;
  std::int64_t amountMinor{}, createdAt{}, completedAt{};
  bool completed{};

  // Version 2 adds this optional field. Version 1 preserves it when editing.
  std::string reference;
};

struct Activity {
  std::string orderId, author, detail;
  std::int64_t time{};
  Change change{};
};

struct Member {
  std::string endpoint, name;
  Role role{};
};

struct Notice {
  std::string id, orderId, customer, author;
  std::int64_t time{};
  bool read{};
};

struct Preferences {
  std::string selected, search, field;
  Filter filter{};
  Sort sort{};
  Theme theme{};
  Language language{};
  int scroll{}, selectionStart{}, selectionEnd{};
  bool editing{};
  Order draft;
};

struct View {
  std::vector<Order> orders;
  std::vector<Activity> history;
  std::vector<Notice> notices;
  std::vector<Member> members;
  Preferences preferences;
  std::string endpoint, workspace, owner, invite, status;
  Role role{};
  bool ready{}, online{}, joined{}, canInvite{};
  int version{2};
};

enum class Action { Create, Edit, Delete, SetCompleted, Invite, Join, ReadNotice, LoadDemo };

struct Command {
  Action action{};
  Order order;
  Order before;
  std::string id, endpoint, name, invite;
  Role role{};
  bool completed{};
};

struct Options {
  std::filesystem::path profile;
  std::string name{"Manager"};
  Language language{};
  bool network{true};
  int version{2};
  std::function<apptraverse::ConnectionAdapters(std::filesystem::path const&)> adapters;
};

class Session {
 public:
  using Changed = std::function<void()>;
  explicit Session(Options options, Changed changed = {});
  ~Session();
  Session(Session const&) = delete;
  Session& operator=(Session const&) = delete;

  View GetView() const;
  void Submit(Command command);
  void SavePreferences(Preferences preferences);
  void Stop();

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace book_orders
