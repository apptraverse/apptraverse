# Shared by both application variants and their cold-load acceptance tests.
# Keep this runtime registration library independent of the graph builder.
add_library(minimal_app_windows STATIC minimal_app_registration.cpp)
target_link_libraries(minimal_app_windows PUBLIC minimal_app_common apptraverse_ui_windows)
target_include_directories(minimal_app_windows PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Only the exporter and ordinary Debug need the authoring graph.
add_library(minimal_app_windows_graph STATIC EXCLUDE_FROM_ALL minimal_app_graph.cpp)
target_link_libraries(minimal_app_windows_graph PUBLIC minimal_app_windows)

add_executable(apptraverse_export_minimal_distilled_graph_windows EXCLUDE_FROM_ALL
  minimal_app_export_windows.cpp)
target_link_libraries(apptraverse_export_minimal_distilled_graph_windows PRIVATE
  minimal_app_windows_graph)

set(_minimal_embed_dir "${CMAKE_CURRENT_BINARY_DIR}/generated_distilled")
if(CMAKE_CONFIGURATION_TYPES)
  string(APPEND _minimal_embed_dir "/$<CONFIG>")
endif()
set(_minimal_embed_header "${_minimal_embed_dir}/embedded_distilled_minimal_app_supply.h")
if(CMAKE_CONFIGURATION_TYPES OR CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_custom_command(OUTPUT "${_minimal_embed_header}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${_minimal_embed_dir}"
    COMMAND apptraverse_export_minimal_distilled_graph_windows "${_minimal_embed_header}"
    DEPENDS apptraverse_export_minimal_distilled_graph_windows
    VERBATIM COMMENT "Export the authored MinimalApp supply")
else()
  set(APPTRAVERSE_MINIMAL_APP_DEBUG_SUPPLY_HEADER
    "${PROJECT_SOURCE_DIR}/build/win64-ninja-msvc-debug/examples/minimal_app/windows/generated_distilled/embedded_distilled_minimal_app_supply.h"
    CACHE FILEPATH "MinimalApp supply produced by the standalone exporter")
  add_custom_command(OUTPUT "${_minimal_embed_header}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${_minimal_embed_dir}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${APPTRAVERSE_MINIMAL_APP_DEBUG_SUPPLY_HEADER}" "${_minimal_embed_header}"
    DEPENDS "${APPTRAVERSE_MINIMAL_APP_DEBUG_SUPPLY_HEADER}" VERBATIM)
endif()
add_custom_target(apptraverse_minimal_app_embedded_supply DEPENDS "${_minimal_embed_header}")
set(APPTRAVERSE_MINIMAL_APP_EMBED_INCLUDE_DIR "${_minimal_embed_dir}" CACHE INTERNAL "")

# Keep the generated header on the embedded session target. In a
# multi-config generator CMake otherwise adds the header's order dependency
# to the ordinary application in Debug too.
add_library(minimal_app_windows_embedded_session STATIC EXCLUDE_FROM_ALL
  minimal_app_model_session.cpp "${_minimal_embed_header}")
target_include_directories(minimal_app_windows_embedded_session PRIVATE "${_minimal_embed_dir}")
target_link_libraries(minimal_app_windows_embedded_session PRIVATE minimal_app_windows)
add_dependencies(minimal_app_windows_embedded_session apptraverse_minimal_app_embedded_supply)
if(MSVC)
  target_compile_options(minimal_app_windows_embedded_session PRIVATE /utf-8)
  target_link_libraries(minimal_app_windows_embedded_session PRIVATE apptraverse_compile_policy)
endif()

add_executable(win32_minimal_app minimal_app_main.cpp
  "$<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/minimal_app_model_session.cpp>")
target_compile_definitions(win32_minimal_app PRIVATE
  "$<$<CONFIG:Debug>:APPTRAVERSE_MINIMAL_APP_DEBUG_BOOTSTRAP>")
target_link_libraries(win32_minimal_app PRIVATE
  "$<$<CONFIG:Debug>:minimal_app_windows_graph>"
  "$<$<NOT:$<CONFIG:Debug>>:minimal_app_windows_embedded_session>")

add_executable(win32_minimal_app_load_only minimal_app_main.cpp)
target_link_libraries(win32_minimal_app_load_only PRIVATE minimal_app_windows_embedded_session)

foreach(_minimal_demo win32_minimal_app win32_minimal_app_load_only)
  target_link_libraries(${_minimal_demo} PRIVATE
    minimal_app_windows
    apptraverse_desktop_profiles
    user32
    gdi32
  )
  target_include_directories(${_minimal_demo} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../common
  )
  if(MSVC)
    target_compile_options(${_minimal_demo} PRIVATE /utf-8)
    set_target_properties(${_minimal_demo} PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_options(${_minimal_demo} PRIVATE /ENTRY:mainCRTStartup)
    target_link_libraries(${_minimal_demo} PRIVATE apptraverse_compile_policy)
    target_link_options(${_minimal_demo} PRIVATE
      "$<$<CONFIG:MinSizeRel>:/LTCG;/GUARD:NO>"
      "$<$<NOT:$<CONFIG:Debug>>:/MAP:$<TARGET_FILE_DIR:${_minimal_demo}>/$<TARGET_FILE_BASE_NAME:${_minimal_demo}>.map>"
    )
  endif()
  if(MINGW)
    set_target_properties(${_minimal_demo} PROPERTIES EXCLUDE_FROM_ALL TRUE)
  endif()
endforeach()
