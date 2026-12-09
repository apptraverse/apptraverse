add_executable(shared_editor WIN32 main.cpp editor_windows_presenter.cpp)
target_link_libraries(shared_editor PRIVATE apptraverse_shared_editor_ui
  apptraverse_ui_windows user32 gdi32 shell32 comctl32)
add_custom_target(apptraverse_generate_editor_ui_supply
  COMMAND $<TARGET_FILE:shared_editor> --distill-only
    "${CMAKE_CURRENT_SOURCE_DIR}/../generated/editor_ui_supply.h"
  DEPENDS shared_editor VERBATIM)
