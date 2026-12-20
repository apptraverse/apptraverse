add_executable(apptraverse_calendar_model_test
  tests/calendar_model_test.cpp windows/calendar_app_graph.cpp common/calendar_prefabs.cpp)
target_link_libraries(apptraverse_calendar_model_test PRIVATE calendar_demo_components)
add_test(NAME apptraverse_calendar_model_test COMMAND apptraverse_calendar_model_test)
set_tests_properties(apptraverse_calendar_model_test PROPERTIES TIMEOUT 60 LABELS "calendar_headless")

add_executable(apptraverse_calendar_reminder_delivery_test tests/calendar_reminder_delivery_test.cpp)
target_include_directories(apptraverse_calendar_reminder_delivery_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(apptraverse_calendar_reminder_delivery_test PRIVATE apptraverse_ui_windows)
target_compile_features(apptraverse_calendar_reminder_delivery_test PRIVATE cxx_std_20)
add_test(NAME apptraverse_calendar_reminder_delivery_test COMMAND apptraverse_calendar_reminder_delivery_test)
set_tests_properties(apptraverse_calendar_reminder_delivery_test PROPERTIES TIMEOUT 20 LABELS "calendar_headless")

set_tests_properties(apptraverse_calendar_data_test apptraverse_calendar_service_test apptraverse_google_oauth_test
  PROPERTIES LABELS "calendar_headless")

add_executable(apptraverse_calendar_win32_test tests/calendar_win32_test.cpp)
target_link_libraries(apptraverse_calendar_win32_test PRIVATE
  apptraverse_compile_policy user32 oleacc oleaut32 ole32 uuid)
target_compile_features(apptraverse_calendar_win32_test PRIVATE cxx_std_20)
if(MINGW)
  target_link_options(apptraverse_calendar_win32_test PRIVATE -municode)
endif()

set(calendar_win32_fixtures calendar_embedded_fixture)
add_executable(calendar_embedded_fixture WIN32 windows/calendar_app.cpp "${calendar_supply}")
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_executable(calendar_debug_fixture WIN32 windows/calendar_app.cpp windows/calendar_app_graph.cpp common/calendar_prefabs.cpp)
  target_compile_definitions(calendar_debug_fixture PRIVATE APPTRAVERSE_CALENDAR_DEBUG_SUPPLY)
  list(APPEND calendar_win32_fixtures calendar_debug_fixture)
endif()

foreach(variant IN LISTS calendar_win32_fixtures)
  configure_calendar_executable(${variant} calendar_service_fixture)
  target_compile_definitions(${variant} PRIVATE APPTRAVERSE_CALENDAR_TEST_FIXTURE)
  add_dependencies(apptraverse_calendar_win32_test ${variant})
  add_test(NAME apptraverse_${variant}_test
    COMMAND apptraverse_calendar_win32_test $<TARGET_FILE:${variant}>)
  set_tests_properties(apptraverse_${variant}_test PROPERTIES RUN_SERIAL TRUE TIMEOUT 90 LABELS "calendar_native")
endforeach()

add_test(NAME apptraverse_calendar_local_restore_test COMMAND apptraverse_calendar_win32_test
  $<TARGET_FILE:calendar_embedded_fixture> --local-restore)
set_tests_properties(apptraverse_calendar_local_restore_test PROPERTIES RUN_SERIAL TRUE TIMEOUT 30 LABELS "calendar_native")

add_test(NAME apptraverse_calendar_offline_restore_test COMMAND apptraverse_calendar_win32_test
  $<TARGET_FILE:calendar_embedded_fixture> --offline-restore)
set_tests_properties(apptraverse_calendar_offline_restore_test PROPERTIES RUN_SERIAL TRUE TIMEOUT 45 LABELS "calendar_native")
