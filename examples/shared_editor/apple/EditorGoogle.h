#pragma once
#include "editor_google_login.h"
namespace apptraverse::example::shared_editor {
// iOS system authentication boundary; invoked only by the explicit model action.
GoogleBrowserOptions MakeIosGoogleOptions();
}
