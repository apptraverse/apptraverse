add_library(termemo_files STATIC files.cpp)
target_include_directories(termemo_files PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(termemo_files PUBLIC cxx_std_20)

add_library(termemo_model STATIC model.cpp)
target_link_libraries(termemo_model PUBLIC termemo_files apptraverse)

if(MSVC)
  target_compile_options(termemo_files PRIVATE /utf-8)
  target_compile_options(termemo_model PRIVATE /utf-8)
endif()

if(BUILD_TESTING)
  add_executable(termemo_files_test files_test.cpp)
  target_link_libraries(termemo_files_test PRIVATE termemo_files)
  add_test(NAME termemo_files_test COMMAND termemo_files_test)

  add_executable(termemo_headless_test headless_test.cpp)
  target_link_libraries(termemo_headless_test PRIVATE termemo_model)
  target_compile_definitions(termemo_headless_test PRIVATE APPTRAVERSE_ENABLE_DISTILLATION)
  add_test(NAME termemo_headless_test COMMAND termemo_headless_test)

  if(MSVC)
    target_compile_options(termemo_files_test PRIVATE /utf-8)
    target_compile_options(termemo_headless_test PRIVATE /utf-8)
  endif()
endif()

if(NOT WIN32)
  return()
endif()

add_library(termemo_windows_controls STATIC windows/windows_controls.cpp)
target_link_libraries(termemo_windows_controls PUBLIC termemo_model apptraverse_ui_windows)
target_include_directories(termemo_windows_controls PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/windows)

add_executable(termemo_windows WIN32 windows/windows_app.cpp windows/termemo.manifest)
target_link_libraries(termemo_windows PRIVATE
  termemo_windows_controls apptraverse_desktop_profiles user32 shell32 ole32 uuid comdlg32)

set(_termemo_gen "${CMAKE_CURRENT_BINARY_DIR}/generated_distilled")
set(_termemo_header "${_termemo_gen}/termemo_supply.h")
file(MAKE_DIRECTORY "${_termemo_gen}")
if(CMAKE_CONFIGURATION_TYPES OR CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_executable(termemo_distill windows/windows_export.cpp windows/windows_supply.cpp)
  target_link_libraries(termemo_distill PRIVATE termemo_windows_controls)
  target_compile_definitions(termemo_distill PRIVATE APPTRAVERSE_ENABLE_DISTILLATION)
  if(MSVC)
    target_compile_options(termemo_distill PRIVATE /utf-8)
  endif()
  add_custom_command(OUTPUT "${_termemo_header}"
    COMMAND termemo_distill "${_termemo_header}"
    DEPENDS termemo_distill
    COMMENT "Distill the command library supply"
    VERBATIM)
else()
  set(APPTRAVERSE_TERMEMO_SUPPLY_HEADER "" CACHE FILEPATH
    "Supply produced by the standalone Debug termemo_distill target")
  if(APPTRAVERSE_TERMEMO_SUPPLY_HEADER)
    add_custom_command(OUTPUT "${_termemo_header}"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${APPTRAVERSE_TERMEMO_SUPPLY_HEADER}" "${_termemo_header}"
      DEPENDS "${APPTRAVERSE_TERMEMO_SUPPLY_HEADER}"
      COMMENT "Embed the authored command library supply"
      VERBATIM)
  else()
    message(FATAL_ERROR
      "Set APPTRAVERSE_TERMEMO_SUPPLY_HEADER to the output of the Debug termemo_distill exporter")
  endif()
endif()

add_custom_target(termemo_embedded_supply DEPENDS "${_termemo_header}")
add_dependencies(termemo_windows termemo_embedded_supply)
target_include_directories(termemo_windows PRIVATE "${_termemo_gen}")
if(MSVC)
  target_compile_options(termemo_windows_controls PRIVATE /utf-8)
  target_compile_options(termemo_windows PRIVATE /utf-8)
  target_link_options(termemo_windows PRIVATE /ENTRY:mainCRTStartup)
endif()

# This exercise starts the shipping executable in a fresh standard profile.
# Run explicitly on an interactive Windows desktop.
if(BUILD_TESTING)
  add_executable(termemo_windows_acceptance EXCLUDE_FROM_ALL qa/windows_acceptance.cpp)
  target_link_libraries(termemo_windows_acceptance PRIVATE
    termemo_files user32 shell32 ole32 uuid)
  if(MSVC)
    target_compile_options(termemo_windows_acceptance PRIVATE /utf-8 /EHsc)
  elseif(MINGW)
    target_link_options(termemo_windows_acceptance PRIVATE -municode)
  endif()
endif()
