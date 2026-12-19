add_executable(apptraverse_calendar_model_test
  tests/calendar_model_test.cpp windows/calendar_app_graph.cpp)
target_link_libraries(apptraverse_calendar_model_test PRIVATE calendar_demo_model apptraverse_ui_windows)
add_test(NAME apptraverse_calendar_model_test COMMAND apptraverse_calendar_model_test)
set_tests_properties(apptraverse_calendar_model_test PROPERTIES TIMEOUT 20)

add_executable(apptraverse_calendar_win32_test tests/calendar_win32_test.cpp)
target_link_libraries(apptraverse_calendar_win32_test PRIVATE apptraverse_compile_policy user32)
target_compile_features(apptraverse_calendar_win32_test PRIVATE cxx_std_20)
if(MINGW)
  target_link_options(apptraverse_calendar_win32_test PRIVATE -municode)
endif()

set(calendar_win32_fixtures calendar_embedded_fixture)
add_executable(calendar_embedded_fixture WIN32 windows/calendar_app.cpp "${calendar_supply}")
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_executable(calendar_debug_fixture WIN32 windows/calendar_app.cpp windows/calendar_app_graph.cpp)
  target_compile_definitions(calendar_debug_fixture PRIVATE APPTRAVERSE_CALENDAR_DEBUG_SUPPLY)
  list(APPEND calendar_win32_fixtures calendar_debug_fixture)
endif()

foreach(variant IN LISTS calendar_win32_fixtures)
  configure_calendar_executable(${variant} calendar_service_fixture)
  target_compile_definitions(${variant} PRIVATE APPTRAVERSE_CALENDAR_TEST_FIXTURE)
  add_dependencies(apptraverse_calendar_win32_test ${variant})
  add_test(NAME apptraverse_${variant}_test
    COMMAND apptraverse_calendar_win32_test $<TARGET_FILE:${variant}>)
  set_tests_properties(apptraverse_${variant}_test PROPERTIES RUN_SERIAL TRUE TIMEOUT 30)
endforeach()

add_test(NAME apptraverse_calendar_local_restore_test COMMAND apptraverse_calendar_win32_test
  $<TARGET_FILE:calendar_embedded_fixture> --local-restore)
set_tests_properties(apptraverse_calendar_local_restore_test PROPERTIES RUN_SERIAL TRUE TIMEOUT 30)
