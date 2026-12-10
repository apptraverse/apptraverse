#pragma once
#include "editor_access.h"

namespace note {
struct GoogleSubject { std::string issuer, subject; };
using GoogleVerify = std::function<std::optional<GoogleSubject>(
    std::string const& token, std::string const& nonce)>;
using GoogleSession = std::function<std::optional<std::string>(std::string const& email)>;
struct GoogleAccountConfig {
  std::string client_id;
  GoogleVerify verify;
  std::string client_type{"desktop"};
  std::uint64_t generation{};
};
GoogleAccountConfig ProductionGoogleAccountConfig(fs::path const& root,
    std::string const& app, AccountSave const& save, std::string const& type = "desktop");
std::string GoogleProofClientType(fs::path const& root, std::string const& app, Reader request);
EditorAccountResult HandleGoogleAccountCommand(unsigned command, unsigned mode,
    std::string const& app, std::string const& linked_email,
    std::string const& source_uid, std::uint64_t request_id, Reader&,
    fs::path const& root, AccountSave const&, GoogleSession const&,
    GoogleAccountConfig const&);
}
