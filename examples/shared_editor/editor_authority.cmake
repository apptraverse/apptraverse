# Reuse this opt-in build's exact SDK/crypto configuration. The source bundle
# also remains a standalone backend project for VM deployment.
if(APPTRAVERSE_BUILD_AETHER_LINK AND NOT ANDROID AND NOT IOS AND NOT EMSCRIPTEN)
  set(_editor_authority_source "${PROJECT_SOURCE_DIR}/services/release_diagnostics/backend/native")
  add_library(apptraverse_shared_editor_authority_wire STATIC
    "${_editor_authority_source}/protocol.cpp" "${_editor_authority_source}/document.cpp"
    "${_editor_authority_source}/client.cpp" "${_editor_authority_source}/transport.cpp"
    "${_editor_authority_source}/distribution_codec.cpp"
    "${_editor_authority_source}/distribution_cli.cpp")
  target_include_directories(apptraverse_shared_editor_authority_wire PUBLIC
    "${_editor_authority_source}" "${CMAKE_CURRENT_SOURCE_DIR}/../update_lab")
  target_link_libraries(apptraverse_shared_editor_authority_wire PUBLIC
    apptraverse_shared_editor_account_wire apptraverse_shared_aether apptraverse_shared_node)
  add_executable(shared_editor_authority_cli
    "${_editor_authority_source}/cli.cpp" editor_private_input.cpp)
  target_compile_definitions(shared_editor_authority_cli PRIVATE NOTE_DISTRIBUTION_CLI=1)
  target_link_libraries(shared_editor_authority_cli PRIVATE apptraverse_shared_editor_authority_wire)
  target_include_directories(shared_editor_authority_cli PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  if(WIN32)
    target_link_libraries(shared_editor_authority_cli PRIVATE advapi32)
  endif()
endif()
