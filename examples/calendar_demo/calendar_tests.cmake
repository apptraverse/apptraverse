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

foreach(variant IN ITEMS win32_calendar_demo win32_calendar_demo_load_only)
  add_dependencies(apptraverse_calendar_win32_test ${variant})
  add_test(NAME apptraverse_${variant}_test
    COMMAND apptraverse_calendar_win32_test $<TARGET_FILE:${variant}>)
  set_tests_properties(apptraverse_${variant}_test PROPERTIES RUN_SERIAL TRUE TIMEOUT 30)
endforeach()

add_test(NAME apptraverse_calendar_local_restore_test COMMAND apptraverse_calendar_win32_test
  $<TARGET_FILE:win32_calendar_demo_load_only> --local-restore)
set_tests_properties(apptraverse_calendar_local_restore_test PROPERTIES RUN_SERIAL TRUE TIMEOUT 30)
