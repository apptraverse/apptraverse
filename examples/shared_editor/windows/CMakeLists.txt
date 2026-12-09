enable_language(RC)
foreach(_editor_version 0 1)
  if(_editor_version EQUAL 0)
    set(_editor_target shared_editor)
    set(_editor_icon "${CMAKE_CURRENT_SOURCE_DIR}/../assets/mark-r0.ico")
    add_executable(${_editor_target} WIN32 main.cpp editor_windows_presenter.cpp editor_windows_logo.cpp)
  else()
    set(_editor_target shared_editor_e1)
    set(_editor_icon "${CMAKE_CURRENT_SOURCE_DIR}/../assets/mark-r2.ico")
    add_executable(${_editor_target} WIN32 EXCLUDE_FROM_ALL main.cpp editor_windows_presenter.cpp editor_windows_logo.cpp)
  endif()
  set(_editor_resource "${CMAKE_CURRENT_BINARY_DIR}/editor-icon-e${_editor_version}.rc")
  file(WRITE "${_editor_resource}" "1 ICON \"${_editor_icon}\"\n")
  target_sources(${_editor_target} PRIVATE "${_editor_resource}")
  target_compile_definitions(${_editor_target} PRIVATE APPTRAVERSE_EDITOR_EXECUTABLE_VERSION=${_editor_version})
  add_dependencies(${_editor_target} shared_editor_bitmap_cache_e${_editor_version})
  add_custom_command(TARGET ${_editor_target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_FILE:shared_editor_bitmap_cache_e${_editor_version}> "$<TARGET_FILE_DIR:${_editor_target}>/shared_editor_bitmap_cache.exe")
  target_link_libraries(${_editor_target} PRIVATE apptraverse_shared_editor_ui
    apptraverse_ui_windows user32 gdi32 shell32 comctl32 windowscodecs msimg32 ole32)
endforeach()
add_custom_target(apptraverse_generate_editor_ui_supply
  COMMAND $<TARGET_FILE:shared_editor> --distill-only
    "${CMAKE_CURRENT_SOURCE_DIR}/../generated/editor_ui_supply.h"
  DEPENDS shared_editor VERBATIM)
