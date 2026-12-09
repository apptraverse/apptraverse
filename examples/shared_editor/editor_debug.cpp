#include "editor_debug.h"
#include "../update_lab/wire.h"
#include <iomanip>
#include <sstream>
namespace apptraverse::example::shared_editor {
namespace {
bool Valid(EditorDebugRecord const& record) {
  if (record.schema != 1 || record.id.size() != 36 || record.scenario.size() > 256 ||
      record.locale.size() > 16 || record.failure.size() > 4096 ||
      record.before.size() > kEditorDebugMaxBytes ||
      record.event_or_publication.size() > kEditorDebugMaxBytes - record.before.size()) return false;
  if (record.source != "ui-publication" && record.source != "model-event" &&
      record.source != "native-crash") return false;
  for (std::size_t i = 0; i < record.id.size(); ++i) {
    bool dash = i == 8 || i == 13 || i == 18 || i == 23;
    char c = record.id[i];
    if (dash ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return true;
}
}
std::string NewEditorDebugId() {
  std::ostringstream raw;
  raw << std::hex << std::setfill('0');
  for (unsigned i = 0; i < 4; ++i) raw << std::setw(8) << ae::ObjId::GenerateUnique().id();
  auto value = raw.str();
  value.insert(20, "-"); value.insert(16, "-"); value.insert(12, "-"); value.insert(8, "-");
  return value;
}
bool EncodeEditorDebugRecord(EditorDebugRecord const& record, std::vector<std::uint8_t>& bytes) {
  if (!Valid(record)) return false;
  auto encoded = update_lab::Encode(record);
  if (encoded.empty() || encoded.size() > kEditorDebugMaxBytes) return false;
  bytes = std::move(encoded); return true;
}
bool DecodeEditorDebugRecord(std::vector<std::uint8_t> const& bytes, EditorDebugRecord& record) {
  if (bytes.size() > kEditorDebugMaxBytes) return false;
  EditorDebugRecord decoded;
  if (!update_lab::Decode(bytes, decoded) || !Valid(decoded)) return false;
  record = std::move(decoded); return true;
}
bool WriteEditorDebugRecord(std::filesystem::path const& path, EditorDebugRecord const& record) {
  std::vector<std::uint8_t> bytes;
  return EncodeEditorDebugRecord(record, bytes) && update_lab::AtomicWrite(path, bytes);
}
bool ReadEditorDebugRecord(std::filesystem::path const& path, EditorDebugRecord& record) {
  std::vector<std::uint8_t> bytes;
  return update_lab::ReadFile(path, bytes, kEditorDebugMaxBytes) && DecodeEditorDebugRecord(bytes, record);
}
bool WriteEditorDebugReceipt(std::filesystem::path const& path,std::string const& id){
  return id.size()==36&&update_lab::AtomicWrite(path,update_lab::Encode(id));
}
bool ReadEditorDebugReceipt(std::filesystem::path const& path,std::string& id){
  std::vector<std::uint8_t> bytes;std::string value;
  if(!update_lab::ReadFile(path,bytes,128)||!update_lab::Decode(bytes,value)||value.size()!=36)return false;
  id=std::move(value);return true;
}
}
