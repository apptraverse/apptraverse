#pragma once
#include <atomic>
#include <filesystem>
#include <string>
namespace apptraverse::example::shared_editor {
struct GoogleBrowserOptions {
  std::string client_id;
  std::filesystem::path python, helper;
};
std::string PublishedGoogleDesktopClient(std::string const& public_configuration);
struct GoogleBrowserResult { std::string proof, error; };
// Background desktop helper. The ID proof uses a private child stdout pipe;
// only public client ID and authority nonce appear in child arguments.
GoogleBrowserResult RunGoogleBrowser(GoogleBrowserOptions const&,
    std::string const& nonce, std::atomic<bool> const& cancel);
}
