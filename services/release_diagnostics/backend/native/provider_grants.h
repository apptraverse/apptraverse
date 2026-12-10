#pragma once
#include "editor_access.h"
namespace note {
EditorAccountResult ReadOrCreateProviderPublicKey(fs::path const& root, std::string const& app, AccountSave const&);
EditorAccountResult HandleEditorWakeGrant(std::string const& app, std::string const& email,
    std::string const& source_uid, std::string const& role, Reader&, fs::path const&, AccountSave const&);
EditorAccountResult HandleProviderGrant(unsigned command, std::string const& app,
    std::string const& email, std::string const& source_uid, std::string const& role,
    Reader&, fs::path const& root, AccountSave const&);
}
