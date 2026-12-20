add_library(calendar_demo_components STATIC calendar_presenters.cpp)
target_link_libraries(calendar_demo_components PUBLIC calendar_demo_model apptraverse_ui_linux)
target_include_directories(calendar_demo_components PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(calendar_distill calendar_distill.cpp calendar_app_graph.cpp ../common/calendar_prefabs.cpp)
target_link_libraries(calendar_distill PRIVATE calendar_demo_components)

set(calendar_supply_directory "${CMAKE_CURRENT_BINARY_DIR}/generated_distilled")
set(calendar_supply "${calendar_supply_directory}/embedded_calendar_supply.h")
file(MAKE_DIRECTORY "${calendar_supply_directory}")
add_custom_command(OUTPUT "${calendar_supply}"
  COMMAND $<TARGET_FILE:calendar_distill>
  WORKING_DIRECTORY "${calendar_supply_directory}"
  DEPENDS calendar_distill
  COMMENT "Distill Linux Calendar supply"
  VERBATIM)

function(configure_linux_calendar target service)
  target_include_directories(${target} PRIVATE "${calendar_supply_directory}")
  target_link_libraries(${target} PRIVATE calendar_demo_components ${service}
    apptraverse_desktop_profiles)
  set_target_properties(${target} PROPERTIES SKIP_BUILD_RPATH TRUE)
endfunction()

add_executable(linux_calendar_demo calendar_app.cpp)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  target_sources(linux_calendar_demo PRIVATE calendar_app_graph.cpp ../common/calendar_prefabs.cpp)
  target_compile_definitions(linux_calendar_demo PRIVATE APPTRAVERSE_CALENDAR_DEBUG_SUPPLY)
else()
  target_sources(linux_calendar_demo PRIVATE "${calendar_supply}")
endif()

configure_linux_calendar(linux_calendar_demo calendar_service)

add_executable(linux_calendar_demo_load_only calendar_app.cpp "${calendar_supply}")
configure_linux_calendar(linux_calendar_demo_load_only calendar_service)

if(BUILD_TESTING)
  add_executable(apptraverse_calendar_model_test
    ../tests/calendar_model_test.cpp calendar_app_graph.cpp ../common/calendar_prefabs.cpp)
  target_link_libraries(apptraverse_calendar_model_test PRIVATE calendar_demo_components)
  add_test(NAME apptraverse_calendar_model_test COMMAND apptraverse_calendar_model_test)
  set_tests_properties(apptraverse_calendar_model_test PROPERTIES TIMEOUT 90 LABELS calendar_headless)

  add_executable(apptraverse_calendar_reminder_delivery_test ../tests/calendar_reminder_delivery_test.cpp)
  target_link_libraries(apptraverse_calendar_reminder_delivery_test PRIVATE calendar_demo_model)
  add_test(NAME apptraverse_calendar_reminder_delivery_test COMMAND apptraverse_calendar_reminder_delivery_test)
  set_tests_properties(apptraverse_calendar_reminder_delivery_test PROPERTIES TIMEOUT 20 LABELS calendar_headless)

  add_executable(calendar_embedded_fixture calendar_app.cpp "${calendar_supply}")
  target_compile_definitions(calendar_embedded_fixture PRIVATE APPTRAVERSE_CALENDAR_TEST_FIXTURE)
  configure_linux_calendar(calendar_embedded_fixture calendar_service_fixture)

  find_program(CALENDAR_XVFB_RUN xvfb-run)
  find_program(CALENDAR_BASH bash)
  if(CALENDAR_XVFB_RUN AND CALENDAR_BASH)
    add_test(NAME apptraverse_linux_calendar_offline_restore_test
      COMMAND "${CALENDAR_XVFB_RUN}" -a "${CALENDAR_BASH}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../tests/calendar_linux_offline_test.sh"
        $<TARGET_FILE:calendar_embedded_fixture>)
    set_tests_properties(apptraverse_linux_calendar_offline_restore_test
      PROPERTIES TIMEOUT 80 LABELS calendar_native)
    find_program(CALENDAR_OPENBOX openbox)
    if(TARGET PkgConfig::X11 AND CALENDAR_OPENBOX)
      add_executable(calendar_test_panel ../tests/calendar_test_panel.cpp)
      target_link_libraries(calendar_test_panel PRIVATE PkgConfig::X11)
      add_test(NAME apptraverse_linux_calendar_tray_loss_test
        COMMAND "${CALENDAR_XVFB_RUN}" -a "${CALENDAR_BASH}"
          "${CMAKE_CURRENT_SOURCE_DIR}/../tests/calendar_linux_tray_test.sh"
          $<TARGET_FILE:calendar_embedded_fixture> $<TARGET_FILE:calendar_test_panel>
          "${CALENDAR_OPENBOX}")
      set_tests_properties(apptraverse_linux_calendar_tray_loss_test
        PROPERTIES TIMEOUT 40 LABELS calendar_native)
    endif()
  endif()
endif()

include("${PROJECT_SOURCE_DIR}/cmake/calendar_linux_minimum_size.cmake")
