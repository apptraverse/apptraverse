add_library(apptraverse_shared_editor_release STATIC editor_release.cpp)
target_link_libraries(apptraverse_shared_editor_release PUBLIC
  apptraverse_shared_editor_account_wire)
target_include_directories(apptraverse_shared_editor_release PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(APPTRAVERSE_BUILD_UPDATE_LAB)
  add_library(apptraverse_shared_editor_update_state INTERFACE)
  target_link_libraries(apptraverse_shared_editor_update_state INTERFACE update_lab_wire)
else()
  add_library(apptraverse_shared_editor_update_state STATIC
    ../update_lab/state_package.cpp ../update_lab/install.cpp ../update_lab/bitmap_cache.cpp
    ../update_lab/device_texture_profile.cpp)
  target_include_directories(apptraverse_shared_editor_update_state PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
  target_link_libraries(apptraverse_shared_editor_update_state PUBLIC
    apptraverse_shared_editor_account_wire PRIVATE ${CMAKE_DL_LIBS})
endif()

# Native offline converter is installed with the matching executable. Its
# platform BMP cache is separate from source PNG/native USER state.
set(_editor_has_bitmap_builder FALSE)
if(WIN32)
  set(_editor_has_bitmap_builder TRUE)
elseif(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(EDITOR_PIXBUF QUIET IMPORTED_TARGET gdk-pixbuf-2.0)
    if(EDITOR_PIXBUF_FOUND)
      set(_editor_has_bitmap_builder TRUE)
    endif()
  endif()
endif()
if(_editor_has_bitmap_builder)
  add_library(apptraverse_shared_editor_cache_builder STATIC EXCLUDE_FROM_ALL editor_cache.cpp)
  target_link_libraries(apptraverse_shared_editor_cache_builder PUBLIC
    apptraverse_shared_editor_release apptraverse_shared_editor_update_state)
  if(WIN32)
    target_link_libraries(apptraverse_shared_editor_cache_builder PRIVATE windowscodecs ole32)
  else()
    target_link_libraries(apptraverse_shared_editor_cache_builder PRIVATE PkgConfig::EDITOR_PIXBUF)
  endif()
  foreach(_editor_cache_e RANGE 0 1)
    add_executable(shared_editor_bitmap_cache_e${_editor_cache_e} EXCLUDE_FROM_ALL main_cache.cpp)
    target_link_libraries(shared_editor_bitmap_cache_e${_editor_cache_e} PRIVATE apptraverse_shared_editor_cache_builder)
    target_compile_definitions(shared_editor_bitmap_cache_e${_editor_cache_e} PRIVATE
      APPTRAVERSE_EDITOR_EXECUTABLE_VERSION=${_editor_cache_e})
    set_target_properties(shared_editor_bitmap_cache_e${_editor_cache_e} PROPERTIES
      OUTPUT_NAME shared_editor_bitmap_cache
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/cache-e${_editor_cache_e}")
  endforeach()
endif()

if(BUILD_TESTING)
  add_executable(apptraverse_shared_editor_release_legacy_fixture editor_release_legacy_fixture.cpp)
  target_link_libraries(apptraverse_shared_editor_release_legacy_fixture PRIVATE apptraverse_shared_editor_account_wire)
  add_executable(apptraverse_shared_editor_release_test editor_release_test.cpp)
  target_link_libraries(apptraverse_shared_editor_release_test PRIVATE
    apptraverse_shared_editor_release apptraverse_shared_editor_update_state
    apptraverse_shared_editor)
  add_dependencies(apptraverse_shared_editor_release_test apptraverse_shared_editor_release_legacy_fixture)
  add_test(NAME apptraverse_shared_editor_release_legacy_fixture
    COMMAND apptraverse_shared_editor_release_legacy_fixture "${CMAKE_CURRENT_BINARY_DIR}/legacy-release-fixture")
  set_tests_properties(apptraverse_shared_editor_release_legacy_fixture PROPERTIES FIXTURES_SETUP editor_release_s0)
  add_test(NAME apptraverse_shared_editor_release_test
    COMMAND apptraverse_shared_editor_release_test ${CMAKE_CURRENT_SOURCE_DIR}/assets "${CMAKE_CURRENT_BINARY_DIR}/legacy-release-fixture")
  set_tests_properties(apptraverse_shared_editor_release_test PROPERTIES FIXTURES_REQUIRED editor_release_s0)
  if(_editor_has_bitmap_builder)
    add_executable(apptraverse_shared_editor_cache_test editor_cache_test.cpp)
    target_link_libraries(apptraverse_shared_editor_cache_test PRIVATE apptraverse_shared_editor_cache_builder)
    add_dependencies(apptraverse_shared_editor_cache_test shared_editor_bitmap_cache_e0 shared_editor_bitmap_cache_e1)
    add_test(NAME apptraverse_shared_editor_cache_test COMMAND apptraverse_shared_editor_cache_test
      ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE:shared_editor_bitmap_cache_e0> $<TARGET_FILE:shared_editor_bitmap_cache_e1>)
  endif()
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
    if(_editor_has_bitmap_builder)
      add_dependencies(apptraverse_shared_editor_update_test shared_editor_bitmap_cache_e0)
      add_custom_command(TARGET apptraverse_shared_editor_update_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:shared_editor_bitmap_cache_e0>
          "$<TARGET_FILE_DIR:apptraverse_shared_editor_update_test>/$<TARGET_FILE_NAME:shared_editor_bitmap_cache_e0>")
    endif()
    add_test(NAME apptraverse_shared_editor_update_test
      COMMAND apptraverse_shared_editor_update_test ${CMAKE_CURRENT_SOURCE_DIR}/assets)
  endif()
endif()
