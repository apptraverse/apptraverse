#include "editor_access.h"
#include <openssl/rand.h>
#include <algorithm>
#include <chrono>
#include <optional>

namespace note {
namespace {
std::uint64_t Now() {
  return std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
}
bool Email(std::string const& value) {
  auto at = value.find('@');
  return at != value.npos && at > 0 && at + 1 < value.size() && at == value.rfind('@') &&
      std::all_of(value.begin(), value.end(), [](unsigned char c) { return c > 32 && c < 127; });
}
bool Hex(std::string const& value, std::size_t size) {
  return value.size() == size && value.find_first_not_of("0123456789abcdef") == value.npos;
}
bool Uid(std::string const& value) {
  if (value.size() != 36) return false;
  auto compact = value;
  for (auto index : {23, 18, 13, 8}) {
    if (compact[index] != '-') return false;
    compact.erase(compact.begin() + index);
  }
  return Hex(compact, 32);
}
std::string Secret() {
  unsigned char raw[32];
  if (RAND_bytes(raw, sizeof raw) != 1) return {};
  constexpr char hex[] = "0123456789abcdef";
  std::string result;
  for (auto byte : raw) { result += hex[byte >> 4]; result += hex[byte & 15]; }
  return result;
}
struct Owner { std::string email, host; };
bool ReadOwner(fs::path const& path, std::optional<Owner>& result) {
  std::optional<Bytes> data;
  if (!ReadAccountRecord(path, data, 4096)) return false;
  if (!data) { result.reset(); return true; }
  Reader record{*data};
  auto schema = record.Number();
  Owner owner{record.Text(254), record.Text(36)};
  if (schema != 1 || !record.Done() || !Email(owner.email) || !Uid(owner.host))
    return false;
  result = std::move(owner);
  return true;
}
EditorAccountResult Reject(std::string text) { return {false, {}, std::move(text)}; }
EditorAccountResult Text(std::string text) {
  EditorAccountResult result{true, {}, {}};
  result.payload.Text(text);
  return result;
}
}

bool ResolveEditorMemberAccount(fs::path const& root, std::string const& app,
    std::uint32_t document, std::string const& endpoint, std::string& account) {
  account.clear();
  if (app != "shared-editor" || !document || !Uid(endpoint)) return false;
  auto application = fs::path{"apps"} / app;
  std::optional<Owner> owner;
  if (!ReadOwner(root / application / "editor-documents" / std::to_string(document), owner) || !owner) return false;
  if (owner->host == endpoint) { account = owner->email; return true; }
  std::optional<Bytes> data;
  if (!ReadAccountRecord(root / application / "editor-members" / std::to_string(document) / endpoint, data) || !data) return false;
  Reader in{*data}; auto version = in.Number(), stored_document = in.Number();
  auto host = in.Text(36), peer = in.Text(36), email = in.Text(254);
  auto admitted_until = in.Number(); // Expiration of original admission proof, not durable membership.
  if (!in.Done() || version != 1 || stored_document != document || host != owner->host ||
      peer != endpoint || !Email(email) || !admitted_until) return false;
  account = std::move(email); return true;
}

bool IsEditorAccountCommand(unsigned command) {
  return command >= EditorDocument && command <= AccountIdentity;
}

EditorAccountResult HandleEditorAccountCommand(unsigned command, std::string const& app,
    std::string const& email, std::string const& source, Reader& request,
    fs::path const& root, AccountSave const& save) {
  if (!Email(email) || !Uid(source)) return Reject("A real authenticated account is required");
  if (command == AccountIdentity) {
    if (!request.Done()) return Reject("Invalid account identity request");
    return Text(email);
  }
  if (app != "shared-editor") return Reject("Invalid editor application");
  auto document = request.Number();
  if (!document || document > UINT32_MAX) return Reject("Invalid document identity");
  auto application = fs::path{"apps"} / app;
  auto owner_path = application / "editor-documents" / std::to_string(document);
  std::optional<Owner> owner;
  if (!ReadOwner(root / owner_path, owner)) return Reject("Account admission storage unavailable");
  if (command == EditorDocument) {
    if (!request.Done()) return Reject("Invalid document ownership request");
    if (owner) {
      if (owner->email != email || owner->host != source) return Reject("Document belongs to another account or endpoint");
    } else {
      Writer record;
      record.Number(1); record.Text(email); record.Text(source);
      if (!save(owner_path, record.bytes)) return Reject("Could not save document ownership");
    }
    return Text("");
  }
  if (!owner) return Reject("Document owner is not registered");
  if (command == EditorInvite) {
    auto allowed = request.Text(254);
    std::transform(allowed.begin(), allowed.end(), allowed.begin(), [](unsigned char c) {
      return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : static_cast<char>(c);
    });
    if (!request.Done() || !Email(allowed) || owner->email != email || owner->host != source)
      return Reject("Only the document owner can invite that account");
    auto invite = Secret();
    if (invite.empty()) return Reject("Invitation generator unavailable");
    Writer record;
    record.Number(1); record.Number(document); record.Text(owner->email);
    record.Text(source); record.Text(allowed); record.Number(Now() + 86400);
    if (!save(application / "editor-invites" / invite, record.bytes)) return Reject("Could not save invitation");
    return Text(std::move(invite));
  }
  if (command == EditorClaim) {
    auto host = request.Text(36), invite = request.Text(64);
    if (!request.Done() || !Uid(host) || !Hex(invite, 64) || host != owner->host || source == host)
      return Reject("Invalid account invitation");
    std::optional<Bytes> data;
    if (!ReadAccountRecord(root / application / "editor-invites" / invite, data))
      return Reject("Account admission storage unavailable");
    if (!data) return Reject("Invitation unavailable");
    Reader record{*data};
    auto schema = record.Number(), invited_document = record.Number();
    auto invited_owner = record.Text(254), invited_host = record.Text(36), allowed = record.Text(254);
    auto expires = record.Number();
    if (!record.Done() || schema != 1 || invited_document != document ||
        invited_owner != owner->email || invited_host != host || allowed != email || expires < Now())
      return Reject("Invitation does not authorize this account and document");
    auto grant = Secret();
    if (grant.empty()) return Reject("Admission generator unavailable");
    Writer admission;
    admission.Number(1); admission.Number(document); admission.Text(host);
    admission.Text(source); admission.Text(email); admission.Number(Now() + 600);
    if (!save(application / "editor-grants" / grant, admission.bytes)) return Reject("Could not save admission grant");
    return Text(std::move(grant));
  }
  if (command == EditorAdmission) {
    auto peer = request.Text(36), grant = request.Text(64);
    if (!request.Done() || !Uid(peer) || !Hex(grant, 64) ||
        owner->email != email || owner->host != source)
      return Reject("Only the document host can approve an admission");
    std::optional<Bytes> data;
    if (!ReadAccountRecord(root / application / "editor-grants" / grant, data))
      return Reject("Account admission storage unavailable");
    if (!data) return Reject("Admission grant unavailable");
    Reader record{*data};
    auto schema = record.Number(), granted_document = record.Number();
    auto host = record.Text(36), endpoint = record.Text(36), account = record.Text(254);
    auto expires = record.Number();
    if (!record.Done() || schema != 1 || granted_document != document || host != source ||
        endpoint != peer || !Email(account) || expires < Now())
      return Reject("Admission grant does not match this endpoint and document");
    if (!save(application / "editor-members" / std::to_string(document) / peer, *data))
      return Reject("Could not save admitted membership");
    return Text(std::move(account));
  }
  return Reject("Unknown editor account command");
}
}
