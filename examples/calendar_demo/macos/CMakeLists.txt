set(calendar_root "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_library(calendar_data STATIC ../common/calendar_data.cpp ../common/google_json.cpp)
target_include_directories(calendar_data PUBLIC "${calendar_root}")
target_link_libraries(calendar_data PUBLIC apptraverse_compile_policy)
target_compile_features(calendar_data PUBLIC cxx_std_20)

add_library(calendar_demo_model STATIC ../common/calendar_model.cpp)
target_include_directories(calendar_demo_model PUBLIC "${calendar_root}")
target_link_libraries(calendar_demo_model PUBLIC apptraverse)

add_library(calendar_mac_components STATIC calendar_presenters.cpp)
target_include_directories(calendar_mac_components PUBLIC "${calendar_root}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(calendar_mac_components PUBLIC calendar_demo_model apptraverse_ui_macos_presenters)

if(NOT CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
  add_library(calendar_mac_graph STATIC calendar_app_graph.cpp ../common/calendar_prefabs.cpp)
  target_link_libraries(calendar_mac_graph PUBLIC calendar_mac_components)

  add_executable(calendar_macos_distill calendar_distill.cpp)
  target_link_libraries(calendar_macos_distill PRIVATE calendar_mac_graph)
endif()

add_library(calendar_mac_google_transport STATIC CalendarGoogleTransport.swift)
set_target_properties(calendar_mac_google_transport PROPERTIES Swift_MODULE_NAME CalendarGoogleTransport)

function(add_calendar_service target)
  add_library(${target} STATIC calendar_service_macos.mm)
  set_target_properties(${target} PROPERTIES LINKER_LANGUAGE OBJCXX)
  target_compile_options(${target} PRIVATE -fobjc-arc -fno-objc-exceptions)
  target_link_libraries(${target} PUBLIC calendar_data PRIVATE calendar_mac_google_transport
    "-framework Foundation" "-framework AppKit" "-framework Security")
endfunction()
add_calendar_service(calendar_service)

set(calendar_embedded_header embedded_calendar_macos_supply.h)
set(calendar_embedded_dir "${CMAKE_CURRENT_BINARY_DIR}/generated_distilled")
set(calendar_embedded_file "${calendar_embedded_dir}/${calendar_embedded_header}")
if(CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
  set(APPTRAVERSE_CALENDAR_MAC_SUPPLY_HEADER "" CACHE FILEPATH
      "Calendar supply emitted by the macOS Debug distiller")
  if(NOT EXISTS "${APPTRAVERSE_CALENDAR_MAC_SUPPLY_HEADER}")
    message(FATAL_ERROR "Build calendar_macos_supply in Debug and pass its header as APPTRAVERSE_CALENDAR_MAC_SUPPLY_HEADER")
  endif()
  add_custom_command(OUTPUT "${calendar_embedded_file}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${calendar_embedded_dir}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${APPTRAVERSE_CALENDAR_MAC_SUPPLY_HEADER}" "${calendar_embedded_file}"
    DEPENDS "${APPTRAVERSE_CALENDAR_MAC_SUPPLY_HEADER}" VERBATIM)
else()
  add_custom_command(OUTPUT "${calendar_embedded_file}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${calendar_embedded_dir}"
    COMMAND $<TARGET_FILE:calendar_macos_distill> "${calendar_embedded_file}"
    DEPENDS calendar_macos_distill
    VERBATIM COMMENT "Distill macOS Calendar supply")
endif()
add_custom_target(calendar_macos_supply DEPENDS "${calendar_embedded_file}")

function(add_calendar_bridge target service fresh)
  add_library(${target} STATIC CalendarMacBridge.mm)
  set_target_properties(${target} PROPERTIES LINKER_LANGUAGE OBJCXX)
  target_compile_options(${target} PRIVATE -fobjc-arc -fno-objc-exceptions)
  target_link_libraries(${target} PUBLIC calendar_mac_components apptraverse_ui_macos_bridge
    apptraverse_desktop_profiles ${service})
  if(fresh)
    target_compile_definitions(${target} PRIVATE APPTRAVERSE_CALENDAR_MAC_DEBUG)
    target_link_libraries(${target} PRIVATE calendar_mac_graph)
  else()
    add_dependencies(${target} calendar_macos_supply)
    target_include_directories(${target} PRIVATE "${calendar_embedded_dir}")
  endif()
endfunction()
set(calendar_fresh OFF)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  set(calendar_fresh ON)
endif()
add_calendar_bridge(calendar_mac_bridge calendar_service "${calendar_fresh}")

add_library(calendar_mac_swift STATIC CalendarMacDesktop.swift CalendarReminderRequest.swift)
set_target_properties(calendar_mac_swift PROPERTIES Swift_MODULE_NAME AppTraverseCalendarMac)
target_include_directories(calendar_mac_swift PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_BINARY_DIR}" PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(calendar_mac_swift PUBLIC apptraverse_ui_macos_swift)

function(add_calendar_entry target source bridge identifier)
  add_library(${target}_swift STATIC ${source})
  set_target_properties(${target}_swift PROPERTIES Swift_MODULE_NAME ${target}Entry)
  target_include_directories(${target}_swift PRIVATE "${PROJECT_SOURCE_DIR}/include")
  target_link_libraries(${target}_swift PRIVATE calendar_mac_swift apptraverse_ui_macos_swift)
  add_executable(${target} MACOSX_BUNDLE calendar_mac_link.mm)
  target_link_libraries(${target} PRIVATE ${target}_swift calendar_mac_swift ${bridge} apptraverse_ui_macos
    "-framework UserNotifications")
  get_filename_component(calendar_swift_bin "${CMAKE_Swift_COMPILER}" DIRECTORY)
  target_link_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${PROJECT_BINARY_DIR}"
    "${calendar_swift_bin}/../lib/swift/macosx")
  target_link_options(${target} PRIVATE "$<$<CONFIG:MinSizeRel>:-Wl,-dead_strip;-Wl,-S>")
  set_target_properties(${target} PROPERTIES LINKER_LANGUAGE OBJCXX
    MACOSX_BUNDLE_BUNDLE_NAME "Google Calendar"
    MACOSX_BUNDLE_GUI_IDENTIFIER "${identifier}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "0.1"
    MACOSX_BUNDLE_BUNDLE_VERSION "1")
endfunction()
add_calendar_entry(macos_calendar_demo CalendarMacMain.swift calendar_mac_bridge org.apptraverse.Calendar)
apptraverse_apple_strip_min_size(macos_calendar_demo)

if(BUILD_TESTING AND CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_executable(apptraverse_calendar_mac_data_test ../tests/calendar_data_test.cpp)
  target_link_libraries(apptraverse_calendar_mac_data_test PRIVATE calendar_data)
  add_test(NAME apptraverse_calendar_mac_data_test COMMAND apptraverse_calendar_mac_data_test)
  add_executable(apptraverse_calendar_mac_model_test tests/calendar_mac_model_test.cpp)
  target_link_libraries(apptraverse_calendar_mac_model_test PRIVATE calendar_mac_graph)
  add_test(NAME apptraverse_calendar_mac_model_test COMMAND apptraverse_calendar_mac_model_test)
  add_executable(apptraverse_calendar_mac_reminder_test
    CalendarReminderRequest.swift tests/CalendarReminderRequestTest.swift)
  add_test(NAME apptraverse_calendar_mac_reminder_test COMMAND apptraverse_calendar_mac_reminder_test)
  set_tests_properties(apptraverse_calendar_mac_data_test apptraverse_calendar_mac_model_test
    apptraverse_calendar_mac_reminder_test
    PROPERTIES LABELS calendar_headless TIMEOUT 60)

  add_calendar_service(calendar_mac_fixture_service)
  target_compile_definitions(calendar_mac_fixture_service PRIVATE APPTRAVERSE_CALENDAR_TEST_FIXTURE)
  add_calendar_bridge(calendar_mac_fixture_bridge calendar_mac_fixture_service OFF)
  add_calendar_entry(calendar_mac_fixture tests/CalendarMacAcceptance.swift calendar_mac_fixture_bridge
    org.apptraverse.Calendar.Acceptance)
  add_test(NAME apptraverse_calendar_mac_native_test COMMAND ${CMAKE_COMMAND}
    "-DCALENDAR_MAC_FIXTURE=$<TARGET_FILE:calendar_mac_fixture>"
    "-DCALENDAR_MAC_TEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/acceptance"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/calendar_mac_acceptance.cmake")
  set_tests_properties(apptraverse_calendar_mac_native_test PROPERTIES LABELS calendar_native RUN_SERIAL TRUE TIMEOUT 500)
  add_test(NAME apptraverse_calendar_mac_reorder_test COMMAND ${CMAKE_COMMAND}
    "-DCALENDAR_MAC_FIXTURE=$<TARGET_FILE:calendar_mac_fixture>"
    "-DCALENDAR_MAC_TEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/acceptance/reorder"
    "-DCALENDAR_MAC_TEST_PHASE=reorder"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/calendar_mac_acceptance.cmake")
  set_tests_properties(apptraverse_calendar_mac_reorder_test PROPERTIES
    LABELS calendar_native RUN_SERIAL TRUE TIMEOUT 260)
endif()
