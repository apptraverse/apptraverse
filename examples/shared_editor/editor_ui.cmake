# UI and live transport are opt-in; pure native-model tests need no SDK.
add_library(apptraverse_shared_editor_ui_user STATIC editor_ui_user.cpp)
target_link_libraries(apptraverse_shared_editor_ui_user PUBLIC apptraverse_shared_editor_release apptraverse_shared_editor)
if(NOT ANDROID AND NOT IOS AND NOT EMSCRIPTEN AND
   (CMAKE_CONFIGURATION_TYPES OR CMAKE_BUILD_TYPE STREQUAL "Debug"))
  add_executable(apptraverse_shared_editor_supply_exporter EXCLUDE_FROM_ALL
    export_ui_supply.cpp editor_ui_model.cpp editor_supply_presenters.cpp)
  target_compile_definitions(apptraverse_shared_editor_supply_exporter PRIVATE
    APPTRAVERSE_EDITOR_UI_PRODUCER APPTRAVERSE_ENABLE_DISTILLATION)
  target_link_libraries(apptraverse_shared_editor_supply_exporter PRIVATE apptraverse_shared_editor apptraverse_shared_editor_ui_user)
  if(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_custom_target(apptraverse_generate_editor_ui_supply
      COMMAND $<TARGET_FILE:apptraverse_shared_editor_supply_exporter>
        "${CMAKE_CURRENT_SOURCE_DIR}/generated/editor_ui_supply.h"
      DEPENDS apptraverse_shared_editor_supply_exporter VERBATIM)
  endif()
endif()
if(NOT ANDROID AND NOT IOS AND NOT EMSCRIPTEN)
  add_executable(shared_editor_debug_replay EXCLUDE_FROM_ALL
    editor_ui_replay.cpp editor_debug_replay.cpp editor_ui_model.cpp editor_supply_presenters.cpp)
  target_link_libraries(shared_editor_debug_replay PRIVATE apptraverse_shared_editor
    apptraverse_shared_editor_ui_user apptraverse_shared_editor_debug)
endif()
if(BUILD_TESTING AND (CMAKE_CONFIGURATION_TYPES OR CMAKE_BUILD_TYPE STREQUAL "Debug"))
  add_executable(apptraverse_shared_editor_ui_model_test
    editor_ui_model_test.cpp editor_ui_model.cpp editor_supply_presenters.cpp)
  target_compile_definitions(apptraverse_shared_editor_ui_model_test PRIVATE
    APPTRAVERSE_EDITOR_UI_PRODUCER APPTRAVERSE_ENABLE_DISTILLATION
    APPTRAVERSE_EDITOR_TEST_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets")
  target_link_libraries(apptraverse_shared_editor_ui_model_test PRIVATE apptraverse_shared_editor apptraverse_shared_editor_ui_user)
  add_test(NAME apptraverse_shared_editor_ui_model_test
    COMMAND apptraverse_shared_editor_ui_model_test CONFIGURATIONS Debug)
  if(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux" OR
     CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    add_test(NAME apptraverse_shared_editor_ui_load_only_test
      COMMAND apptraverse_shared_editor_ui_model_test --load-only CONFIGURATIONS Debug)
  endif()
  if(NOT ANDROID AND NOT IOS AND NOT EMSCRIPTEN)
    add_executable(apptraverse_shared_editor_fault_probe editor_fault_probe.cpp editor_ui_model.cpp editor_supply_presenters.cpp)
    target_compile_definitions(apptraverse_shared_editor_fault_probe PRIVATE APPTRAVERSE_EDITOR_UI_PRODUCER APPTRAVERSE_ENABLE_DISTILLATION)
    target_link_libraries(apptraverse_shared_editor_fault_probe PRIVATE apptraverse_shared_editor apptraverse_shared_editor_ui_user apptraverse_shared_editor_debug apptraverse_shared_editor_session)
    add_dependencies(apptraverse_shared_editor_fault_probe shared_editor_debug_replay)
    add_test(NAME apptraverse_shared_editor_fault_test COMMAND ${CMAKE_COMMAND}
      -DPROBE=$<TARGET_FILE:apptraverse_shared_editor_fault_probe>
      -DREPLAY=$<TARGET_FILE:shared_editor_debug_replay>
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/fault-acceptance
      -P ${CMAKE_CURRENT_SOURCE_DIR}/editor_fault_test.cmake)
  endif()
endif()
if(APPTRAVERSE_BUILD_AETHER_LINK)
  add_library(apptraverse_shared_editor_ui STATIC
    editor_ui_model.cpp editor_ui_session.cpp editor_debug_replay.cpp)
  target_include_directories(apptraverse_shared_editor_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(apptraverse_shared_editor_ui PUBLIC
    apptraverse_shared_editor_session apptraverse_shared_editor_ui_user
    PRIVATE apptraverse_shared_aether apptraverse_shared_editor_update)
  if(EMSCRIPTEN OR APPLE OR ANDROID)
    target_compile_definitions(apptraverse_shared_editor_ui PUBLIC
      "$<$<CONFIG:Debug>:APPTRAVERSE_EDITOR_UI_PRODUCER>"
      "$<$<CONFIG:Debug>:APPTRAVERSE_ENABLE_DISTILLATION>")
  endif()
  if(EMSCRIPTEN)
    add_subdirectory(web)
  elseif(WIN32)
    add_subdirectory(windows)
  elseif(APPLE)
    add_subdirectory(apple)
  elseif(TARGET apptraverse_ui_linux)
    add_subdirectory(linux)
  endif()
endif()
