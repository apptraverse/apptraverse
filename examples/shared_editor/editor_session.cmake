if(APPTRAVERSE_BUILD_UPDATE_LAB)
  # UpdateLab is declared later by the root project; reuse its one wire object.
  add_library(apptraverse_shared_editor_account_wire INTERFACE)
  target_link_libraries(apptraverse_shared_editor_account_wire INTERFACE update_lab_wire)
else()
  add_library(apptraverse_shared_editor_account_wire STATIC
    ../update_lab/wire.cpp ../update_lab/resolve.cpp)
  target_link_libraries(apptraverse_shared_editor_account_wire PUBLIC apptraverse)
endif()
include(editor_push_cli.cmake)
apptraverse_add_editor_push_cli("${CMAKE_CURRENT_SOURCE_DIR}" apptraverse_shared_editor_account_wire)
add_library(apptraverse_shared_editor_session STATIC editor_session.cpp editor_mailbox.cpp
  editor_transfer.cpp editor_google_login.cpp)
target_sources(apptraverse_shared_editor_session PRIVATE editor_push_local.cpp)
target_link_libraries(apptraverse_shared_editor_session PUBLIC
  apptraverse_shared_editor apptraverse_shared_editor_account_wire apptraverse_shared_editor_debug
  apptraverse_shared_editor_service_clients)
target_include_directories(apptraverse_shared_editor_session PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR})

if(NOT ANDROID AND NOT IOS AND NOT EMSCRIPTEN AND
   (CMAKE_CONFIGURATION_TYPES OR CMAKE_BUILD_TYPE STREQUAL "Debug"))
  add_executable(apptraverse_shared_editor_event_supply_exporter EXCLUDE_FROM_ALL
    export_event_supply.cpp editor_session.cpp editor_push_local.cpp
    editor_mailbox.cpp editor_update.cpp)
  target_compile_definitions(apptraverse_shared_editor_event_supply_exporter PRIVATE
    APPTRAVERSE_EDITOR_EVENT_SUPPLY_PRODUCER)
  target_link_libraries(apptraverse_shared_editor_event_supply_exporter PRIVATE
    apptraverse_shared_editor_session)
  add_custom_target(apptraverse_generate_editor_event_supply
    COMMAND $<TARGET_FILE:apptraverse_shared_editor_event_supply_exporter>
      "${CMAKE_CURRENT_SOURCE_DIR}/generated/editor_session_event_supply.h"
      "${CMAKE_CURRENT_SOURCE_DIR}/generated/editor_push_event_supply.h"
      "${CMAKE_CURRENT_SOURCE_DIR}/generated/editor_mailbox_event_supply.h"
      "${CMAKE_CURRENT_SOURCE_DIR}/generated/editor_update_event_supply.h"
    DEPENDS apptraverse_shared_editor_event_supply_exporter VERBATIM)
endif()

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
