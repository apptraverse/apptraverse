add_library(apptraverse_shared_editor STATIC editor_model.cpp)
target_link_libraries(apptraverse_shared_editor PUBLIC apptraverse_shared_node)
target_include_directories(apptraverse_shared_editor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
include(editor_session.cmake)
include(editor_update.cmake)
include(editor_authority.cmake)

if(APPTRAVERSE_BUILD_AETHER_LINK AND NOT ANDROID AND NOT IOS AND NOT EMSCRIPTEN)
  add_executable(shared_editor_headless main_headless.cpp)
  target_link_libraries(shared_editor_headless PRIVATE
    apptraverse_shared_editor_session apptraverse_shared_aether)
  add_executable(shared_editor_mailbox_headless main_mailbox.cpp)
  target_link_libraries(shared_editor_mailbox_headless PRIVATE
    apptraverse_shared_editor_session apptraverse_shared_aether)
endif()
include(editor_ui.cmake)

if(BUILD_TESTING)
  add_executable(apptraverse_shared_editor_model_test editor_model_test.cpp)
  target_link_libraries(apptraverse_shared_editor_model_test PRIVATE apptraverse_shared_editor)
  add_test(NAME apptraverse_shared_editor_model_test
    COMMAND apptraverse_shared_editor_model_test)
endif()
