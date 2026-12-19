if(WIN32)
  set(_desktop_profile_source src/platform/windows/win_desktop_profile.cpp)
  set(_desktop_profile_libraries shell32 ole32 uuid)
elseif(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
  set(_desktop_profile_source src/platform/macos/macos_desktop_profile.mm)
  set(_desktop_profile_libraries "-framework Foundation")
elseif(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
  set(_desktop_profile_source src/platform/linux/linux_desktop_profile.cpp)
  set(_desktop_profile_libraries)
else()
  return()
endif()

add_library(apptraverse_desktop_profiles STATIC
  src/platform/desktop_profile.cpp ${_desktop_profile_source})
target_include_directories(apptraverse_desktop_profiles PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(apptraverse_desktop_profiles PUBLIC cxx_std_20)
target_link_libraries(apptraverse_desktop_profiles PUBLIC apptraverse_compile_policy
  PRIVATE ${_desktop_profile_libraries})
