#pragma once
#include "editor_debug.h"
namespace apptraverse::example::shared_editor {
// Resumes the recorded native boundary in an isolated Domain/mirror. A recorded
// intentional fault terminates this process again, by the original Apply path.
bool ReplayEditorDebugRecord(EditorDebugRecord const& record);
}
