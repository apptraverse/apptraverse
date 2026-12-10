#pragma once
#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
namespace apptraverse::example::shared_editor {
struct GoogleBrowserResult { std::string proof, error; };
using GoogleInteractiveCompletion=std::function<void(GoogleBrowserResult)>;
struct GoogleBrowserOptions {
  std::string client_id;
  std::filesystem::path python, helper;
  std::string type{"desktop"};
  std::function<void(std::string,std::string,GoogleInteractiveCompletion)> interactive;
  std::function<void()> cancel_interactive;
};
std::string PublishedGoogleDesktopClient(std::string const& public_configuration);
std::string PublishedGoogleClient(std::string const& public_configuration,std::string const& type);
// Background desktop helper. The ID proof uses a private child stdout pipe;
// only public client ID and authority nonce appear in child arguments.
GoogleBrowserResult RunGoogleBrowser(GoogleBrowserOptions const&,
    std::string const& nonce, std::atomic<bool> const& cancel);
}
