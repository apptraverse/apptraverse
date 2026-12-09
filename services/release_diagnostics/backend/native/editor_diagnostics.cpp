#include "editor_diagnostics.h"
#include <algorithm>
#include <chrono>
#include <optional>

namespace note {
namespace {
constexpr std::uint64_t kMaximum = 16 * 1024 * 1024;
struct Metadata {
  std::string id, endpoint, email, source, scenario, locale;
  std::uint64_t release{}, executable{}, sequence{}, target{}, size{}, received{};
};
std::uint64_t Now() {
  return std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
}
bool Id(std::string const& value) {
  if (value.size() != 36) return false;
  for (unsigned i = 0; i < 36; ++i) {
    bool dash = i == 8 || i == 13 || i == 18 || i == 23;
    if (dash ? value[i] != '-' : !((value[i] >= '0' && value[i] <= '9') || (value[i] >= 'a' && value[i] <= 'f'))) return false;
  }
  return true;
}
Writer EncodeMetadata(Metadata const& value) {
  Writer out;
  out.Number(1); out.Text(value.id); out.Text(value.endpoint); out.Text(value.email);
  out.Text(value.source); out.Text(value.scenario); out.Text(value.locale);
  out.Number(value.release); out.Number(value.executable); out.Number(value.sequence);
  out.Number(value.target); out.Number(value.size); out.Number(value.received);
  return out;
}
bool DecodeMetadata(Bytes const& bytes, Metadata& value) {
  Reader in{bytes};
  auto version = in.Number();
  value.id = in.Text(36); value.endpoint = in.Text(36); value.email = in.Text(254);
  value.source = in.Text(32); value.scenario = in.Text(256); value.locale = in.Text(16);
  value.release = in.Number(); value.executable = in.Number(); value.sequence = in.Number();
  value.target = in.Number(); value.size = in.Number(); value.received = in.Number();
  return version == 1 && in.Done() && Id(value.id) && Id(value.endpoint) && value.size && value.size <= kMaximum;
}
bool Same(Metadata a, Metadata b) {
  a.received = b.received = 0;
  return EncodeMetadata(a).bytes == EncodeMetadata(b).bytes;
}
EditorAccountResult Reject(char const* text) { return {false, {}, text}; }
EditorAccountResult Text(std::string value) {
  EditorAccountResult result{true, {}, {}}; result.payload.Text(value); return result;
}
}
bool IsEditorDiagnosticCommand(unsigned command) {
  return command >= DebugBegin && command <= DebugRead;
}
EditorAccountResult HandleEditorDiagnosticCommand(unsigned command, std::string const& app,
    std::string const& email, std::string const& uid, std::string const& role,
    Reader& request, fs::path const& root, AccountSave const& save) {
  if (app != "shared-editor" || email == "test" || email.empty() || !Id(uid))
    return Reject("A real editor account is required");
  auto application = fs::path{"apps"} / app;
  if (command == DebugList) {
    auto limit = request.Number(); auto cursor = request.Text(36);
    if (!request.Done() || !limit || limit > 100 || (!cursor.empty() && !Id(cursor)) ||
        (role != "owner" && role != "developer")) return Reject("Detailed diagnostics require developer access");
    auto directory = root / application / "debug-records";
    std::error_code error;
    std::vector<Metadata> records;
    bool const exists = fs::exists(directory, error);
    if (error) return Reject("Diagnostics storage unavailable");
    if (exists) {
      fs::directory_iterator entry{directory, error}, end;
      for (; !error && entry != end; entry.increment(error)) {
        auto name = entry->path().filename().string();
        if (!Id(name) || (!cursor.empty() && name <= cursor)) continue;
        std::optional<Bytes> bytes;
        if (!ReadAccountRecord(entry->path() / "metadata", bytes)) return Reject("Diagnostics storage unavailable");
        if (!bytes) continue; // An unfinished upload has no published metadata.
        Metadata metadata;
        if (!DecodeMetadata(*bytes, metadata)) return Reject("Invalid stored diagnostic metadata");
        records.push_back(std::move(metadata));
      }
      if (error) return Reject("Diagnostics storage unavailable");
    }
    std::sort(records.begin(), records.end(), [](auto const& a, auto const& b) { return a.id < b.id; });
    bool more = records.size() > limit;
    if (more) records.resize(limit);
    EditorAccountResult result{true, {}, {}};
    result.payload.Number(records.size());
    for (auto const& record : records) result.payload.Blob(EncodeMetadata(record).bytes);
    result.payload.Text(more ? records.back().id : "");
    return result;
  }
  auto id = request.Text(36);
  if (!Id(id)) return Reject("Invalid diagnostic identity");
  auto upload = application / "debug-uploads" / uid / id;
  auto complete = application / "debug-records" / id;
  if (command == DebugRead) {
    auto offset = request.Number();
    if (!request.Done() || (role != "owner" && role != "developer"))
      return Reject("Detailed diagnostics require developer access");
    std::optional<Bytes> metadata, payload;
    if (!ReadAccountRecord(root / complete / "metadata", metadata) || !metadata ||
        !ReadAccountRecord(root / complete / "payload", payload, kMaximum) || !payload)
      return Reject("Diagnostic record unavailable");
    Metadata decoded;
    if (!DecodeMetadata(*metadata, decoded) || decoded.size != payload->size() || offset > payload->size())
      return Reject("Invalid diagnostic offset or stored record");
    EditorAccountResult result{true, {}, {}};
    result.payload.Number(payload->size());
    result.payload.Blob(std::span{*payload}.subspan(offset).first(
        std::min<std::size_t>(payload->size() - offset, artifact_chunk)));
    return result;
  }
  if (command == DebugBegin) {
    Metadata next;
    next.id = id; next.endpoint = uid; next.email = email;
    next.source = request.Text(32); next.scenario = request.Text(256);
    next.release = request.Number(); next.executable = request.Number(); next.locale = request.Text(16);
    next.sequence = request.Number(); next.target = request.Number(); next.size = request.Number(); next.received = Now();
    if (!request.Done() || !next.size || next.size > kMaximum ||
        (next.source != "ui-publication" && next.source != "model-event" && next.source != "native-crash") ||
        next.release > UINT32_MAX || next.executable > UINT32_MAX || next.target > UINT32_MAX)
      return Reject("Invalid diagnostic recording");
    std::optional<Bytes> existing;
    if (!ReadAccountRecord(root / complete / "metadata", existing)) return Reject("Diagnostics storage unavailable");
    if (existing) {
      Metadata prior;
      if (!DecodeMetadata(*existing, prior) || !Same(prior, next)) return Reject("Diagnostic identity already used");
      return Text(std::to_string(prior.size));
    }
    if (!ReadAccountRecord(root / upload / "metadata", existing)) return Reject("Diagnostics storage unavailable");
    if (existing) {
      Metadata prior;
      if (!DecodeMetadata(*existing, prior) || !Same(prior, next)) return Reject("Different recording already started");
    } else if (!save(upload / "metadata", EncodeMetadata(next).bytes) || !save(upload / "payload.part", {}))
      return Reject("Could not persist diagnostic upload");
    std::optional<Bytes> part;
    if (!ReadAccountRecord(root / upload / "payload.part", part, kMaximum) || !part || part->size() > next.size)
      return Reject("Diagnostic upload storage unavailable");
    return Text(std::to_string(part->size()));
  }
  std::optional<Bytes> metadata, part;
  if (!ReadAccountRecord(root / upload / "metadata", metadata) || !metadata ||
      !ReadAccountRecord(root / upload / "payload.part", part, kMaximum) || !part)
    return Reject("Start the diagnostic upload first");
  Metadata current;
  if (!DecodeMetadata(*metadata, current) || current.endpoint != uid || current.email != email)
    return Reject("Diagnostic upload belongs to another account");
  if (command == DebugChunk) {
    auto offset = request.Number(); auto chunk = request.Blob(artifact_chunk);
    if (!request.Done() || chunk.empty() || offset > part->size() || offset > current.size ||
        chunk.size() > current.size - offset) return Reject("Invalid diagnostic chunk");
    if (offset == part->size()) {
      part->insert(part->end(), chunk.begin(), chunk.end());
      if (!save(upload / "payload.part", *part)) return Reject("Could not persist diagnostic chunk");
    } else if (chunk.size() > part->size() - offset ||
               !std::equal(chunk.begin(), chunk.end(), part->begin() + offset))
      return Reject("Retried diagnostic chunk differs");
    return Text(std::to_string(offset + chunk.size()));
  }
  if (command != DebugFinish || !request.Done() || part->size() != current.size)
    return Reject("Diagnostic recording incomplete");
  std::optional<Bytes> published;
  if (!ReadAccountRecord(root / complete / "metadata", published)) return Reject("Diagnostics storage unavailable");
  if (published) {
    Metadata previous;
    if (!DecodeMetadata(*published, previous) || !Same(previous, current)) return Reject("Diagnostic identity already used");
    return Text(id);
  }
  if (!save(complete / "payload", *part) || !save(complete / "metadata", *metadata))
    return Reject("Could not publish diagnostic recording");
  return Text(id);
}
}
