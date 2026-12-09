#pragma once
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
namespace apptraverse::example::shared_editor {
// Separate native ClientLocalState graph, never a Document/USER dependency.
class EditorPushLocal {
 public:
  EditorPushLocal(std::filesystem::path directory,std::function<bool()> flush);
  ~EditorPushLocal();
  bool Open();
  bool Set(std::string service,std::string provider,std::string address,bool remove);
  bool Confirm();
  bool Pending() const;
  bool Removing() const;
  std::string const& Service() const;
  std::string const& Provider() const;
  std::string const& Address() const;
 private:struct Impl;std::unique_ptr<Impl> impl_;
};
}
