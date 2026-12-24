// SPDX-License-Identifier: Apache-2.0
#include "store.h"

#include <algorithm>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <vector>

#include <sqlite3.h>

namespace apptraverse::state_copy {
namespace {

using std::string_view;

void Exec(sqlite3* db, const char* sql) {
  if (sqlite3_exec(db, sql, nullptr, nullptr, nullptr) != SQLITE_OK)
    throw std::runtime_error(sqlite3_errmsg(db));
}

class Statement {
 public:
  Statement(sqlite3* db, const char* sql,
            std::initializer_list<string_view> arguments) : db_(db) {
    sqlite3_stmt* statement = nullptr;
    const auto result = sqlite3_prepare_v2(db, sql, -1, &statement, nullptr);
    statement_.reset(statement);
    if (result != SQLITE_OK) throw std::runtime_error(sqlite3_errmsg(db));
    int index = 1;
    for (auto argument : arguments) {
      if (sqlite3_bind_text(statement, index++,
                            argument.empty() ? "" : argument.data(),
                            static_cast<int>(argument.size()), SQLITE_TRANSIENT) != SQLITE_OK)
        throw std::runtime_error(sqlite3_errmsg(db));
    }
  }
  bool Row() {
    const auto result = sqlite3_step(statement_.get());
    if (result == SQLITE_ROW) return true;
    if (result != SQLITE_DONE) throw std::runtime_error(sqlite3_errmsg(db_));
    return false;
  }
  std::string Text(int column) {
    auto* data = sqlite3_column_text(statement_.get(), column);
    if (!data) throw std::runtime_error("Missing SQLite column");
    return {reinterpret_cast<const char*>(data),
            static_cast<std::size_t>(sqlite3_column_bytes(statement_.get(), column))};
  }

 private:
  sqlite3* db_;
  std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement_{nullptr,
                                                                     sqlite3_finalize};
};

bool Run(sqlite3* db, const char* sql, std::initializer_list<string_view> args) {
  return Statement{db, sql, args}.Row();
}

class Transaction {
 public:
  explicit Transaction(sqlite3* db) : db_(db) { Exec(db_, "BEGIN IMMEDIATE"); }
  ~Transaction() {
    if (db_) sqlite3_exec(db_, "ROLLBACK", nullptr, nullptr, nullptr);
  }
  void Commit() {
    Exec(db_, "COMMIT");
    db_ = nullptr;
  }
 private:
  sqlite3* db_;
};

bool IsHex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }

std::vector<string_view> Split(string_view frame) {
  std::vector<string_view> fields;
  for (;;) {
    const auto index = frame.find('\t');
    fields.push_back(frame.substr(0, index));
    if (index == string_view::npos || fields.size() > 8) return fields;
    frame.remove_prefix(index + 1);
  }
}

bool Member(sqlite3* db, string_view app, string_view client) {
  return Run(db, "SELECT 1 FROM members WHERE app=?1 AND client=?2", {app, client});
}

std::string Dispatch(sqlite3* db, string_view actor, const std::vector<string_view>& f,
                     bool count_download) {
  constexpr string_view denied = "DENIED";
  const auto command = f[2];
  const auto app = f[3];
  if (!IsUid(app)) return "BAD_REQUEST";
  if (actor == app && Run(db, "SELECT 1 FROM apps WHERE uid=?1", {app})) {
    if (command != "ALLOW" && command != "REVOKE" && command != "USAGE")
      return std::string{denied};
    if (f.size() != 5 || !IsUid(f[4]) || f[4] == app) return "BAD_REQUEST";
    const auto client = f[4];
    if (command == "ALLOW") {
      Run(db, "INSERT OR IGNORE INTO members VALUES(?1,?2)", {app, client});
      return "OK";
    }
    if (command == "REVOKE") {
      Run(db, "DELETE FROM members WHERE app=?1 AND client=?2", {app, client});
      Run(db, "DELETE FROM grants WHERE app=?1 AND (recipient=?2 OR tree IN"
              " (SELECT id FROM trees WHERE app=?1 AND owner=?2))", {app, client});
      return "OK";
    }
    Statement query{db, R"sql(
        SELECT (SELECT count(*) FROM trees WHERE app=?1 AND owner=?2),
               (SELECT count(*) FROM nodes n JOIN trees t
                ON n.app=t.app AND n.tree=t.id WHERE t.app=?1 AND t.owner=?2),
               (SELECT coalesce(sum(length(n.payload)/2),0) FROM nodes n JOIN trees t
                ON n.app=t.app AND n.tree=t.id WHERE t.app=?1 AND t.owner=?2),
               coalesce((SELECT downloads FROM usage WHERE app=?1 AND client=?2),0),
               coalesce((SELECT bytes FROM usage WHERE app=?1 AND client=?2),0)
      )sql", {app, client}};
    query.Row();
    std::string reply{"OK"};
    for (int column = 0; column < 5; ++column) reply += '\t' + query.Text(column);
    return reply;
  }

  if (!Member(db, app, actor)) return std::string{denied};
  if (f.size() < 5 || !IsUid(f[4])) return "BAD_REQUEST";
  const auto tree = f[4];
  if (command == "CREATE" && f.size() == 5) {
    Run(db, "INSERT OR IGNORE INTO trees VALUES(?1,?2,?3)", {app, tree, actor});
    return sqlite3_changes(db) ? "OK" : "CONFLICT";
  }

  const bool owner = Run(db, "SELECT 1 FROM trees WHERE app=?1 AND id=?2 AND owner=?3",
                         {app, tree, actor});
  const bool tree_access = owner || Run(db, "SELECT 1 FROM grants WHERE app=?1 AND tree=?2"
                                           " AND node='' AND recipient=?3", {app, tree, actor});
  if (command == "GET" && f.size() == 6 && IsUid(f[5])) {
    const auto node = f[5];
    if (!tree_access && !Run(db, "SELECT 1 FROM grants WHERE app=?1 AND tree=?2"
                                    " AND node=?3 AND recipient=?4", {app, tree, node, actor}))
      return std::string{denied};
    Statement query{db, "SELECT payload,length(payload)/2 FROM nodes"
                        " WHERE app=?1 AND tree=?2 AND id=?3", {app, tree, node}};
    if (!query.Row()) return "MISSING";
    const auto payload = query.Text(0);
    if (!count_download) return "OK\t" + payload;
    const auto bytes = query.Text(1);
    Run(db, "INSERT INTO usage VALUES(?1,?2,1,CAST(?3 AS INTEGER))"
            " ON CONFLICT(app,client) DO UPDATE SET downloads=downloads+1,bytes=bytes+excluded.bytes",
        {app, actor, bytes});
    return "OK\t" + payload;
  }
  if (command == "LIST" && f.size() == 6 && (f[5].empty() || IsUid(f[5]))) {
    if (!tree_access) return std::string{denied};
    Statement query{db, "SELECT id,parent FROM nodes WHERE app=?1 AND tree=?2 AND id>?3"
                        " ORDER BY id LIMIT 64", {app, tree, f[5]}};
    std::string reply{"OK"};
    while (query.Row()) reply += '\t' + query.Text(0) + ':' + query.Text(1);
    return reply;
  }
  if (command == "COPY" && f.size() == 6 && IsUid(f[5])) {
    if (!tree_access) return std::string{denied};
    Run(db, "INSERT OR IGNORE INTO trees VALUES(?1,?2,?3)", {app, f[5], actor});
    if (!sqlite3_changes(db)) return "CONFLICT";
    Run(db, "INSERT INTO nodes SELECT app,?3,id,parent,payload FROM nodes"
            " WHERE app=?1 AND tree=?2", {app, tree, f[5]});
    return "OK";
  }
  if (!owner) return std::string{denied};

  if (command == "ADD" && f.size() == 8 && IsUid(f[6])) {
    const auto parent = f[5];
    const auto payload = f[7];
    if (payload.size() % 2 || !std::all_of(payload.begin(), payload.end(), IsHex))
      return "BAD_REQUEST";
    if (!parent.empty()) {
      if (!IsUid(parent)) return "BAD_REQUEST";
      if (!Run(db, "SELECT 1 FROM nodes WHERE app=?1 AND tree=?2 AND id=?3",
               {app, tree, parent})) return "MISSING";
    }
    if (Run(db, "SELECT 1 FROM nodes WHERE app=?1 AND tree=?2 LIMIT 1 OFFSET 4095",
            {app, tree})) return "LIMIT";
    Run(db, "INSERT OR IGNORE INTO nodes VALUES(?1,?2,?3,?4,?5)",
        {app, tree, f[6], parent, payload});
    return sqlite3_changes(db) ? "OK" : "CONFLICT";
  }

  if ((command == "SHARE" || command == "UNSHARE") && f.size() == 7 && IsUid(f[6])) {
    const auto node = f[5];
    const auto recipient = f[6];
    if (!node.empty()) {
      if (!IsUid(node)) return "BAD_REQUEST";
      if (!Run(db, "SELECT 1 FROM nodes WHERE app=?1 AND tree=?2 AND id=?3",
               {app, tree, node})) return "MISSING";
    }
    if (command == "SHARE") {
      if (!Member(db, app, recipient)) return std::string{denied};
      Run(db, "INSERT OR IGNORE INTO grants VALUES(?1,?2,?3,?4)", {app, tree, node, recipient});
    } else {
      Run(db, "DELETE FROM grants WHERE app=?1 AND tree=?2 AND node=?3 AND recipient=?4",
          {app, tree, node, recipient});
    }
    return "OK";
  }
  if (command == "DELETE" && f.size() == 6) {
    const auto node = f[5];
    if (node.empty()) {
      Run(db, "DELETE FROM trees WHERE app=?1 AND id=?2", {app, tree});
      return "OK";
    }
    if (!IsUid(node)) return "BAD_REQUEST";
    Run(db, R"sql(
      WITH RECURSIVE branch(id) AS (
        SELECT ?3 UNION ALL SELECT n.id FROM nodes n JOIN branch b ON n.parent=b.id
        WHERE n.app=?1 AND n.tree=?2
      )
      DELETE FROM nodes WHERE app=?1 AND tree=?2 AND id IN (SELECT id FROM branch)
    )sql", {app, tree, node});
    return sqlite3_changes(db) ? "OK" : "MISSING";
  }
  return "BAD_REQUEST";
}

}  // namespace

bool IsUid(std::string_view value) {
  if (value.size() != 36 || value == "00000000-0000-0000-0000-000000000000") return false;
  for (std::size_t index = 0; index < value.size(); ++index) {
    const auto separator = index == 8 || index == 13 || index == 18 || index == 23;
    if (separator ? value[index] != '-' : !IsHex(value[index])) return false;
  }
  return true;
}

Store::Store(const std::filesystem::path& path) {
  const auto utf8 = path.u8string();
  const auto result = sqlite3_open_v2(reinterpret_cast<const char*>(utf8.c_str()), &db_,
                                      SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
  try {
    if (result != SQLITE_OK) throw std::runtime_error("Cannot open State Copy database");
    sqlite3_busy_timeout(db_, 5000);
    Exec(db_, "PRAGMA foreign_keys=ON; PRAGMA synchronous=FULL;");
    {
      Statement journal{db_, "PRAGMA journal_mode=WAL", {}};
      if (!journal.Row() || journal.Text(0) != "wal")
        throw std::runtime_error("State Copy requires a WAL-capable database");
    }
    Transaction transaction{db_};
    Exec(db_, R"sql(
      CREATE TABLE IF NOT EXISTS apps(uid TEXT PRIMARY KEY);
      CREATE TABLE IF NOT EXISTS members(app TEXT, client TEXT, PRIMARY KEY(app,client),
        FOREIGN KEY(app) REFERENCES apps(uid));
      CREATE TABLE IF NOT EXISTS trees(app TEXT, id TEXT, owner TEXT,
        PRIMARY KEY(app,id), FOREIGN KEY(app) REFERENCES apps(uid));
      CREATE INDEX IF NOT EXISTS tree_owners ON trees(app,owner);
      CREATE TABLE IF NOT EXISTS nodes(app TEXT, tree TEXT, id TEXT, parent TEXT, payload TEXT,
        PRIMARY KEY(app,tree,id), FOREIGN KEY(app,tree) REFERENCES trees(app,id) ON DELETE CASCADE);
      CREATE INDEX IF NOT EXISTS node_children ON nodes(app,tree,parent);
      CREATE TABLE IF NOT EXISTS grants(app TEXT, tree TEXT, node TEXT, recipient TEXT,
        PRIMARY KEY(app,tree,node,recipient),
        FOREIGN KEY(app,tree) REFERENCES trees(app,id) ON DELETE CASCADE);
      CREATE TABLE IF NOT EXISTS usage(app TEXT, client TEXT, downloads INTEGER, bytes INTEGER,
        PRIMARY KEY(app,client), FOREIGN KEY(app) REFERENCES apps(uid));
      CREATE TRIGGER IF NOT EXISTS remove_node_grants AFTER DELETE ON nodes BEGIN
        DELETE FROM grants WHERE app=OLD.app AND tree=OLD.tree AND node=OLD.id;
      END;
    )sql");
    transaction.Commit();
  } catch (...) {
    sqlite3_close(db_);
    throw;
  }
}

Store::~Store() { sqlite3_close(db_); }

std::unique_ptr<Store> Store::Open(const std::filesystem::path& path, std::string& error) try {
  return std::unique_ptr<Store>{new Store(path)};
} catch (const std::exception& failure) {
  error = failure.what();
  return {};
}

bool Store::Enroll(std::string_view app_uid, std::string& error) try {
  if (!IsUid(app_uid)) {
    error = "Invalid application UID";
    return false;
  }
  Run(db_, "INSERT OR IGNORE INTO apps VALUES(?1)", {app_uid});
  return true;
} catch (const std::runtime_error& failure) {
  error = failure.what();
  return false;
}

std::string Store::Handle(std::string_view actor, std::string_view frame) {
  if (!IsUid(actor) || frame.size() > kMaxFrame) return {};
  const auto fields = Split(frame);
  if (fields.size() < 2 || fields[0] != "SC1" || !IsUid(fields[1])) return {};

  std::string prefix = "SC1\t" + std::string{fields[1]} + '\t';
  if (fields.size() < 4 || fields.size() > 8) return prefix + "BAD_REQUEST";
  const auto now = std::chrono::steady_clock::now();
  while (!recent_.empty() && recent_.front().expires <= now) recent_.pop_front();
  const auto previous = std::find_if(recent_.begin(), recent_.end(), [&](const auto& entry) {
    return entry.actor == actor && entry.frame.starts_with(prefix);
  });
  if (previous != recent_.end()) {
    if (previous->frame != frame) return prefix + "CONFLICT";
    if (!previous->status.empty()) return prefix + previous->status;
  }
  try {
    Transaction transaction{db_};
    auto result = Dispatch(db_, actor, fields, previous == recent_.end());
    transaction.Commit();
    if (previous == recent_.end()) {
      // Replay only status codes. Successful reads must check current permissions.
      if (recent_.size() == 64) recent_.pop_front();
      const bool read = result.starts_with("OK\t") || (fields[2] == "LIST" && result == "OK");
      recent_.push_back({std::string{actor}, std::string{frame},
                         read ? std::string{} : result,
                         now + std::chrono::seconds{45}});
    }
    return prefix + result;
  } catch (const std::runtime_error&) {
    return prefix + "STORE_ERROR";
  }
}

}  // namespace apptraverse::state_copy
