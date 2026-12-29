cmake_minimum_required(VERSION 3.20)
project(ApplicationProfileTest LANGUAGES CXX)
include(CTest)
set(PROFILE_FILE "${CMAKE_CURRENT_SOURCE_DIR}/local.cmake" CACHE FILEPATH "Fixture profile")
include(../../cmake/apptraverse_application_profile.cmake)
apptraverse_application_profile("${PROFILE_FILE}")

if(APPTRAVERSE_ENABLE_TELEMETRY OR APPTRAVERSE_BUILD_TELEMETRY_LINK
    OR APPTRAVERSE_BUILD_UPDATE_LAB OR APPTRAVERSE_BUILD_STATE_COPY
    OR APPTRAVERSE_MAILBOX_SERVICE_UID OR APPTRAVERSE_AETHER_NATIVE_WEBSOCKET
    OR APPTRAVERSE_AETHER_STREAM_HIERARCHY OR NOT AE_SODIUM_ONLY
    OR NOT APPTRAVERSE_MINIMUM_64 OR NOT APPTRAVERSE_BUILD_AETHER_LINK STREQUAL AT_AETHER)
  message(FATAL_ERROR "Unexpected SDK options")
endif()

# This fixture tests the profile without fetching the SDK or contacting services.
# The imported targets are just markers for the selected link dependencies.
foreach(dependency apptraverse_shared_node apptraverse_shared_aether aether)
  add_library(${dependency} INTERFACE)
  target_compile_definitions(${dependency} INTERFACE "WITH_${dependency}")
endforeach()
add_executable(profile_test profile.cpp)
target_link_libraries(profile_test PRIVATE apptraverse_application_profile)
add_test(NAME profile_header COMMAND profile_test)
add_test(NAME profile_validation COMMAND "${CMAKE_COMMAND}"
  "-DGENERATOR=${CMAKE_GENERATOR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/validate.cmake")
