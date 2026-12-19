add_library(calendar_data STATIC common/calendar_data.cpp common/google_json.cpp)
target_include_directories(calendar_data PUBLIC "${CMAKE_CURRENT_LIST_DIR}")
target_compile_features(calendar_data PUBLIC cxx_std_20)
target_link_libraries(calendar_data PUBLIC apptraverse_compile_policy)

set(calendar_native_libraries winhttp ws2_32 bcrypt shell32 advapi32)
add_library(calendar_service STATIC windows/calendar_service.cpp windows/google_oauth.cpp)
target_link_libraries(calendar_service PUBLIC calendar_data PRIVATE ${calendar_native_libraries})

if(BUILD_TESTING)
  add_library(calendar_service_fixture STATIC windows/calendar_service.cpp windows/google_oauth.cpp)
  target_compile_definitions(calendar_service_fixture PRIVATE APPTRAVERSE_CALENDAR_TEST_FIXTURE)
  target_link_libraries(calendar_service_fixture PUBLIC calendar_data PRIVATE ${calendar_native_libraries})

  add_executable(apptraverse_calendar_data_test tests/calendar_data_test.cpp)
  target_link_libraries(apptraverse_calendar_data_test PRIVATE calendar_data)
  add_test(NAME apptraverse_calendar_data_test COMMAND apptraverse_calendar_data_test)

  add_executable(apptraverse_calendar_service_test tests/calendar_service_test.cpp)
  target_link_libraries(apptraverse_calendar_service_test PRIVATE calendar_service_fixture)
  add_test(NAME apptraverse_calendar_service_test COMMAND apptraverse_calendar_service_test)

  add_executable(apptraverse_google_oauth_test tests/google_oauth_test.cpp)
  target_link_libraries(apptraverse_google_oauth_test PRIVATE calendar_data ${calendar_native_libraries})
  add_test(NAME apptraverse_google_oauth_test COMMAND apptraverse_google_oauth_test)
endif()
