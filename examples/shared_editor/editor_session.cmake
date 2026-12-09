if(APPTRAVERSE_BUILD_UPDATE_LAB)
  # UpdateLab is declared later by the root project; reuse its one wire object.
  add_library(apptraverse_shared_editor_account_wire INTERFACE)
  target_link_libraries(apptraverse_shared_editor_account_wire INTERFACE update_lab_wire)
else()
  add_library(apptraverse_shared_editor_account_wire STATIC
    ../update_lab/wire.cpp ../update_lab/resolve.cpp)
  target_link_libraries(apptraverse_shared_editor_account_wire PUBLIC apptraverse)
endif()
add_library(apptraverse_shared_editor_session STATIC editor_session.cpp editor_mailbox.cpp editor_accounts.cpp editor_transfer.cpp editor_google_login.cpp)
target_sources(apptraverse_shared_editor_session PRIVATE editor_push.cpp editor_push_local.cpp editor_private_input.cpp)
if(WIN32)
  target_link_libraries(apptraverse_shared_editor_session PUBLIC advapi32)
endif()
if(NOT ANDROID AND NOT IOS AND NOT EMSCRIPTEN)
  add_executable(shared_editor_push_cli main_push.cpp)
  target_link_libraries(shared_editor_push_cli PRIVATE apptraverse_shared_editor_session)
  if(APPTRAVERSE_BUILD_AETHER_LINK)
    target_compile_definitions(shared_editor_push_cli PRIVATE APPTRAVERSE_PUSH_NATIVE_NETWORK=1)
    target_link_libraries(shared_editor_push_cli PRIVATE apptraverse_shared_aether)
  endif()
endif()
add_library(apptraverse_shared_editor_debug STATIC editor_debug.cpp)
target_link_libraries(apptraverse_shared_editor_debug PUBLIC apptraverse_shared_editor_account_wire)
target_include_directories(apptraverse_shared_editor_debug PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(apptraverse_shared_editor_session PUBLIC
  apptraverse_shared_editor apptraverse_shared_editor_account_wire apptraverse_shared_editor_debug)
target_include_directories(apptraverse_shared_editor_session PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR})

if(BUILD_TESTING)
  add_executable(apptraverse_shared_editor_push_test editor_push_test.cpp)
  target_link_libraries(apptraverse_shared_editor_push_test PRIVATE apptraverse_shared_editor_session)
  add_test(NAME apptraverse_shared_editor_push_test COMMAND apptraverse_shared_editor_push_test)
  add_executable(apptraverse_shared_editor_legacy_fixture editor_legacy_fixture.cpp)
  target_link_libraries(apptraverse_shared_editor_legacy_fixture PRIVATE
    apptraverse_shared_editor)
  add_executable(apptraverse_shared_editor_session_test editor_session_test.cpp)
  target_link_libraries(apptraverse_shared_editor_session_test PRIVATE
    apptraverse_shared_editor_session)
  add_test(NAME apptraverse_shared_editor_session_test
    COMMAND apptraverse_shared_editor_session_test
      $<TARGET_FILE:apptraverse_shared_editor_legacy_fixture>)
  add_dependencies(apptraverse_shared_editor_session_test
    apptraverse_shared_editor_legacy_fixture)
  add_executable(apptraverse_shared_editor_mailbox_test editor_mailbox_test.cpp)
  target_link_libraries(apptraverse_shared_editor_mailbox_test PRIVATE
    apptraverse_shared_editor_session)
  add_test(NAME apptraverse_shared_editor_mailbox_test
    COMMAND apptraverse_shared_editor_mailbox_test)
  add_executable(apptraverse_shared_editor_accounts_test editor_accounts_test.cpp)
  target_link_libraries(apptraverse_shared_editor_accounts_test PRIVATE
    apptraverse_shared_editor_session)
  add_test(NAME apptraverse_shared_editor_accounts_test
    COMMAND apptraverse_shared_editor_accounts_test)
endif()
