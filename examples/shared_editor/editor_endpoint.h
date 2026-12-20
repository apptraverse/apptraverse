#pragma once
#include <filesystem>
#include <optional>
#include <string_view>
namespace apptraverse::example::shared_editor {
// Existing SelectClient names are durable identity selectors. Never rename
// them or select a different one merely because a caller shares an SDK path.
inline constexpr char kEditorGuiClientName[]="shared-node-editor";
inline constexpr char kEditorHeadlessClientName[]="shared-editor";
inline constexpr char kEditorOperatorClientName[]="shared-editor-push-cli";
enum class EditorEndpointIdentity { Gui,Headless,Operator };
inline std::optional<EditorEndpointIdentity> ParseEditorEndpointIdentity(std::string_view value){
  if(value=="gui")return EditorEndpointIdentity::Gui;
  if(value=="headless")return EditorEndpointIdentity::Headless;
  if(value=="operator")return EditorEndpointIdentity::Operator;
  return {};
}
inline char const* EditorEndpointClientName(EditorEndpointIdentity identity){
  switch(identity){case EditorEndpointIdentity::Gui:return kEditorGuiClientName;
    case EditorEndpointIdentity::Headless:return kEditorHeadlessClientName;
    case EditorEndpointIdentity::Operator:return kEditorOperatorClientName;}
  return nullptr;
}
inline std::filesystem::path EditorEndpointSdkPath(std::filesystem::path const& profile){return profile/"sdk";}
inline std::filesystem::path EditorReplicaCheckpointDirectory(
    std::filesystem::path const& replica) {
  return replica / "local" / "checkpoint";
}
inline std::filesystem::path EditorEndpointLockPath(std::filesystem::path const& profile){return profile/"editor-session.lock";}
}
