add_library(apptraverse_shared_editor_release STATIC editor_release.cpp)
target_link_libraries(apptraverse_shared_editor_release PUBLIC
  apptraverse_shared_editor_account_wire)
target_include_directories(apptraverse_shared_editor_release PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(APPTRAVERSE_BUILD_UPDATE_LAB)
  add_library(apptraverse_shared_editor_update_state INTERFACE)
  target_link_libraries(apptraverse_shared_editor_update_state INTERFACE update_lab_wire)
else()
  add_library(apptraverse_shared_editor_update_state STATIC
    ../update_lab/state_package.cpp ../update_lab/install.cpp ../update_lab/bitmap_cache.cpp)
  target_include_directories(apptraverse_shared_editor_update_state PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
  target_link_libraries(apptraverse_shared_editor_update_state PUBLIC
    apptraverse_shared_editor_account_wire)
endif()

if(BUILD_TESTING)
  add_executable(apptraverse_shared_editor_release_test editor_release_test.cpp)
  target_link_libraries(apptraverse_shared_editor_release_test PRIVATE
    apptraverse_shared_editor_release apptraverse_shared_editor_update_state
    apptraverse_shared_editor)
  add_test(NAME apptraverse_shared_editor_release_test
    COMMAND apptraverse_shared_editor_release_test ${CMAKE_CURRENT_SOURCE_DIR}/assets)
endif()

if(NOT ANDROID AND NOT IOS AND NOT EMSCRIPTEN)
  add_executable(shared_editor_pack EXCLUDE_FROM_ALL editor_pack.cpp)
  target_link_libraries(shared_editor_pack PRIVATE apptraverse_shared_editor_release
    apptraverse_shared_editor_update_state)
  add_executable(shared_editor_launcher EXCLUDE_FROM_ALL ../update_lab/launcher.cpp)
  target_link_libraries(shared_editor_launcher PRIVATE apptraverse_shared_editor_update_state)
endif()

if(APPTRAVERSE_BUILD_AETHER_LINK)
  add_library(apptraverse_shared_editor_update STATIC editor_update.cpp ../update_lab/download.cpp)
  target_link_libraries(apptraverse_shared_editor_update PUBLIC
    apptraverse_shared_editor_release apptraverse_shared_editor_update_state)
  if(APPTRAVERSE_BUILD_UPDATE_LAB)
    target_link_libraries(apptraverse_shared_editor_update PRIVATE update_lab_network)
  else()
    target_sources(apptraverse_shared_editor_update PRIVATE ../update_lab/network.cpp)
    target_link_libraries(apptraverse_shared_editor_update PRIVATE aether)
  endif()
  if(BUILD_TESTING)
    add_executable(apptraverse_shared_editor_update_test editor_update_test.cpp)
    target_link_libraries(apptraverse_shared_editor_update_test PRIVATE
      apptraverse_shared_editor_update apptraverse_shared_editor)
    add_test(NAME apptraverse_shared_editor_update_test
      COMMAND apptraverse_shared_editor_update_test ${CMAKE_CURRENT_SOURCE_DIR}/assets)
  endif()
endif()
