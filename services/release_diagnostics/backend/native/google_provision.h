#pragma once
#include "editor_access.h"
namespace note {
struct GoogleProviderSettings {
  std::uint64_t generation{}, changed_at{}, verified_at{};
  bool enabled{};
  std::string client_type, client_id;
};
struct RegistrationSettings {
  std::uint64_t generation{}, changed_at{};
  bool configured{};
  std::string parent_uid{"3ac93165-3d37-4970-87a6-fa4ee27744e4"};
};
bool ReadGoogleProvider(fs::path const& root, std::string const& app, std::string const& type,
                        GoogleProviderSettings&, bool& exists);
bool MarkGoogleProviderVerified(fs::path const& root, std::string const& app,
                                 GoogleProviderSettings const&, AccountSave const&);
bool IsProviderProvisionCommand(unsigned);
EditorAccountResult HandleProviderProvision(unsigned, std::string const& app,
    std::string const& email, std::string const& role, Reader&,
    fs::path const& root, AccountSave const&);
EditorAccountResult PublicGoogleProvider(fs::path const& root, std::string const& app, std::string const& type = "desktop");
EditorAccountResult PublicRegistrationProvider(fs::path const& root, std::string const& app);
}
