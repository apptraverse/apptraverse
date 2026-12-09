#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include "aether-objects/obj/obj_id.h"
#include "aether-miscpp/reflect/reflect.h"
namespace apptraverse::example::shared_editor {
inline constexpr std::uint64_t kEditorDebugMaxBytes = 16 * 1024 * 1024;
struct EditorDebugRecord {
  unsigned schema{1};
  std::string id, source, scenario, locale;
  unsigned release{}, executable{};
  std::uint64_t sequence{};
  ae::ObjId target;
  // UI: exact native bytes captured before ctor/ApplyStructural. Model: native
  // SharedGraphSnapshots captured before Apply plus the actual ingress Event.
  std::vector<std::uint8_t> before, event_or_publication;
  std::string failure;
  AE_REFLECT_MEMBERS(schema, id, source, scenario, locale, release, executable,
                     sequence, target, before, event_or_publication, failure)
};
std::string NewEditorDebugId();
bool EncodeEditorDebugRecord(EditorDebugRecord const&, std::vector<std::uint8_t>&);
bool DecodeEditorDebugRecord(std::vector<std::uint8_t> const&, EditorDebugRecord&);
bool WriteEditorDebugRecord(std::filesystem::path const&, EditorDebugRecord const&);
bool ReadEditorDebugRecord(std::filesystem::path const&, EditorDebugRecord&);
bool WriteEditorDebugReceipt(std::filesystem::path const&,std::string const& record_id);
bool ReadEditorDebugReceipt(std::filesystem::path const&,std::string& record_id);
}
