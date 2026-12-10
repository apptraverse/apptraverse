#include "google_provision.h"
#include <chrono>

namespace note {
namespace {
std::uint64_t Now() { return std::chrono::duration_cast<std::chrono::seconds>(
    std::chrono::system_clock::now().time_since_epoch()).count(); }
fs::path GooglePath(std::string const& app, std::string const& type) { return fs::path{"apps"} / app / "provider-config/google" / type; }
fs::path RegistrationPath(std::string const& app) { return fs::path{"apps"} / app / "provider-config/aether-registration"; }
bool ClientId(std::string const& value) {
  constexpr std::string_view suffix = ".apps.googleusercontent.com";
  return value.size() > suffix.size() && value.size() <= 256 && value.ends_with(suffix) &&
      value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") == value.npos;
}
bool ParentUid(std::string const& value) {
  if (value.size() != 36) return false;
  for (std::size_t i = 0; i < 36; ++i) {
    bool dash = i == 8 || i == 13 || i == 18 || i == 23;
    if (dash ? value[i] != '-' : !((value[i] >= '0' && value[i] <= '9') || (value[i] >= 'a' && value[i] <= 'f'))) return false;
  }
  return value != "00000000-0000-0000-0000-000000000000";
}
Bytes Encode(GoogleProviderSettings const& settings) {
  Writer out;
  out.Number(1); out.Number(settings.generation); out.Number(settings.enabled ? 1 : 0);
  out.Text(settings.client_type); out.Text(settings.client_id); out.Number(settings.changed_at); out.Number(settings.verified_at);
  return std::move(out.bytes);
}
EditorAccountResult Reject(char const* text) { return {false, {}, text}; }
EditorAccountResult Text(std::string text) {
  EditorAccountResult result{true, {}, {}}; result.payload.Text(text); return result;
}
std::string GoogleJson(GoogleProviderSettings const& settings) {
  // IDs and type are validated ASCII public metadata. No provider secret,
  // account token, authorization code, subject or helper path is returned.
  return "{\"schema\":1,\"configured\":" + std::string{settings.enabled ? "true" : "false"} +
      ",\"generation\":" + std::to_string(settings.generation) +
      ",\"type\":\"" + settings.client_type + "\",\"client_id\":\"" + settings.client_id +
      "\",\"client_id_public\":true,\"secret_required\":false,\"secret_present\":false," +
      "\"verified_at\":" + std::to_string(settings.verified_at) +
      ",\"changed_at\":" + std::to_string(settings.changed_at) + "}";
}
bool ReadRegistration(fs::path const& root, std::string const& app, RegistrationSettings& settings) {
  std::optional<Bytes> bytes;
  if (!ReadAccountRecord(root / RegistrationPath(app), bytes)) return false;
  settings = {};
  if (!bytes) return true;
  Reader in{*bytes};
  auto version = in.Number(); settings.generation = in.Number(); auto configured = in.Number();
  settings.parent_uid = in.Text(36); settings.changed_at = in.Number();
  settings.configured = configured == 1;
  return in.Done() && version == 1 && configured <= 1 && ParentUid(settings.parent_uid);
}
std::string RegistrationJson(RegistrationSettings const& settings, std::string const& app) {
  return "{\"schema\":1,\"application\":\"" + app + "\",\"generation\":" + std::to_string(settings.generation) +
      ",\"configured\":" + (settings.configured ? "true" : "false") +
      ",\"parent_uid\":\"" + settings.parent_uid +
      "\",\"applies_to\":\"new-native-identities\",\"preserves_existing_uid\":true," +
      "\"google_oauth\":false,\"changed_at\":" + std::to_string(settings.changed_at) + "}";
}
}
bool ReadGoogleProvider(fs::path const& root, std::string const& app, std::string const& type,
                        GoogleProviderSettings& settings, bool& exists) {
  if (type != "desktop" && type != "web" && type != "ios") return false;
  std::optional<Bytes> bytes;
  if (!ReadAccountRecord(root / GooglePath(app, type), bytes)) return false;
  exists = bytes.has_value(); settings = {}; settings.client_type = type;
  if (!bytes) return true;
  Reader in{*bytes};
  auto version = in.Number(); settings.generation = in.Number(); auto enabled = in.Number();
  settings.client_type = in.Text(16); settings.client_id = in.Text(256);
  settings.changed_at = in.Number(); settings.verified_at = in.Number(); settings.enabled = enabled == 1;
  return in.Done() && version == 1 && enabled <= 1 && settings.client_type == type &&
      (!settings.enabled || ((settings.client_type == "desktop" || settings.client_type == "web" || settings.client_type == "ios") && ClientId(settings.client_id)));
}
bool MarkGoogleProviderVerified(fs::path const& root, std::string const& app,
                                 GoogleProviderSettings const& verified, AccountSave const& save) {
  GoogleProviderSettings current; bool exists{};
  if (!ReadGoogleProvider(root, app, verified.client_type, current, exists) || !exists || !current.enabled ||
      current.generation != verified.generation || current.client_id != verified.client_id ||
      current.client_type != verified.client_type) return false;
  current.verified_at = Now();
  return save(GooglePath(app, verified.client_type), Encode(current));
}
EditorAccountResult PublicGoogleProvider(fs::path const& root, std::string const& app, std::string const& type) {
  GoogleProviderSettings settings; bool exists{};
  if (!ReadGoogleProvider(root, app, type, settings, exists)) return Reject("Google provider configuration unavailable");
  return Text(GoogleJson(settings));
}
EditorAccountResult PublicRegistrationProvider(fs::path const& root, std::string const& app) {
  RegistrationSettings settings;
  if (!ReadRegistration(root, app, settings)) return Reject("Native registration configuration unavailable");
  return Text(RegistrationJson(settings, app));
}
bool IsProviderProvisionCommand(unsigned command) {
  return command == GoogleConfigure || command == GoogleStatus || command == GoogleDisable ||
      command == RegistrationConfigure || command == RegistrationStatus || command == RegistrationReset;
}
EditorAccountResult HandleProviderProvision(unsigned command, std::string const& app,
    std::string const& email, std::string const& role, Reader& request,
    fs::path const& root, AccountSave const& save) {
  if (app == "console" || !Identifier(app) || email.empty() || email == "test" || role != "owner")
    return Reject("Application owner permission is required");
  if (command == GoogleStatus || command == RegistrationStatus) {
    auto type = command == GoogleStatus ? request.Text(16) : std::string{};
    if (!request.Done()) return Reject("Invalid provider status request");
    return command == GoogleStatus ? PublicGoogleProvider(root, app, type) : PublicRegistrationProvider(root, app);
  }
  auto expected = request.Number();
  if (command == GoogleConfigure || command == GoogleDisable) {
    auto type = request.Text(16);
    GoogleProviderSettings current; bool exists{};
    if (!ReadGoogleProvider(root, app, type, current, exists)) return Reject("Google provider configuration unavailable");
    if (current.generation != expected || expected == UINT64_MAX) return Reject("Provider configuration changed; reload its status");
    GoogleProviderSettings next; next.client_type = type;
    next.generation = expected + 1; next.changed_at = Now();
    if (command == GoogleConfigure) {
      next.client_id = request.Text(256); next.enabled = true;
      if ((next.client_type != "desktop" && next.client_type != "web" && next.client_type != "ios") || !ClientId(next.client_id))
        return Reject("Use a Google desktop/iOS PKCE or web GIS client ID; no client secret is accepted");
    }
    if (!request.Done()) return Reject("Invalid provider settings; no secret is required by these sign-in flows");
    if (!save(GooglePath(app, type), Encode(next))) return Reject("Could not persist Google provider settings");
    return Text(GoogleJson(next));
  }
  if (command == RegistrationConfigure || command == RegistrationReset) {
    RegistrationSettings current;
    if (!ReadRegistration(root, app, current)) return Reject("Native registration configuration unavailable");
    if (current.generation != expected || expected == UINT64_MAX) return Reject("Registration configuration changed; reload its status");
    RegistrationSettings next;
    next.generation = expected + 1; next.changed_at = Now();
    if (command == RegistrationConfigure) {
      next.parent_uid = request.Text(36); next.configured = true;
      if (!ParentUid(next.parent_uid)) return Reject("Invalid native registration parent UID");
    }
    if (!request.Done()) return Reject("Invalid native registration settings");
    Writer out; out.Number(1); out.Number(next.generation); out.Number(next.configured ? 1 : 0);
    out.Text(next.parent_uid); out.Number(next.changed_at);
    if (!save(RegistrationPath(app), out.bytes)) return Reject("Could not persist native registration settings");
    return Text(RegistrationJson(next, app));
  }
  return Reject("Unknown provider provisioning operation");
}
}
