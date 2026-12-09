#pragma once
#include "editor_access.h"
namespace note {
EditorAccountResult HandleProviderGrant(unsigned command, std::string const& app,
    std::string const& email, std::string const& source_uid, std::string const& role,
    Reader&, fs::path const& root, AccountSave const&);
}
