set_source_files_properties(../apple/ChatBridge.mm AcceptanceBridge.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc -fno-objc-exceptions")
add_library(apptraverse_chat_macos_bridge STATIC ../apple/ChatBridge.mm)
include_directories("${CMAKE_CURRENT_SOURCE_DIR}/../apple")
target_link_libraries(apptraverse_chat_macos_bridge PRIVATE apptraverse_shared_chat_ui
  apptraverse_ui_macos_bridge "-framework Foundation")
foreach(_kind product acceptance)
  if(_kind STREQUAL "acceptance" AND NOT BUILD_TESTING)
    continue()
  endif()
  set(_swift apptraverse_chat_macos_${_kind}_swift)
  add_library(${_swift} STATIC ../apple/ChatPush.swift ../apple/ChatPresenter.swift ChatMain.swift Acceptance.swift)
  set_target_properties(${_swift} PROPERTIES Swift_MODULE_NAME ChatMac_${_kind})
  target_include_directories(${_swift} PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_SOURCE_DIR}/include/apptraverse/platform/macos")
  target_link_libraries(${_swift} PRIVATE apptraverse_ui_macos)
  if(_kind STREQUAL "product")
    target_compile_options(${_swift} PRIVATE "SHELL:-import-objc-header ${CMAKE_CURRENT_SOURCE_DIR}/../apple/ChatBridge.h")
    set(_app shared_node_chat)
    add_executable(${_app} MACOSX_BUNDLE link.mm)
    set_target_properties(${_app} PROPERTIES
      MACOSX_BUNDLE_BUNDLE_NAME "SharedNode Chat"
      MACOSX_BUNDLE_GUI_IDENTIFIER "org.apptraverse.SharedNodeChat.macos"
      MACOSX_BUNDLE_BUNDLE_VERSION "1" MACOSX_BUNDLE_SHORT_VERSION_STRING "0.1")
  else()
    target_compile_options(${_swift} PRIVATE -DCHAT_ACCEPTANCE
      "SHELL:-import-objc-header ${CMAKE_CURRENT_SOURCE_DIR}/AcceptanceBridge.h")
    set(_app apptraverse_shared_chat_macos_acceptance)
    add_executable(${_app} EXCLUDE_FROM_ALL link.mm AcceptanceBridge.mm)
  endif()
  target_link_libraries(${_app} PRIVATE ${_swift} apptraverse_chat_macos_bridge
    apptraverse_shared_chat_session "-framework AppKit" "-framework SwiftUI" "-framework UserNotifications")
  set_target_properties(${_app} PROPERTIES LINKER_LANGUAGE OBJCXX)
endforeach()
if(BUILD_TESTING)
  include("${CMAKE_CURRENT_SOURCE_DIR}/../apple/LocalFixture.cmake")
  apptraverse_add_shared_chat_apple_fixture(macos)
  add_executable(apptraverse_shared_chat_macos_local_acceptance EXCLUDE_FROM_ALL
    link.mm AcceptanceBridge.mm)
  target_link_libraries(apptraverse_shared_chat_macos_local_acceptance PRIVATE
    apptraverse_chat_macos_acceptance_swift apptraverse_chat_macos_fixture_bridge
    apptraverse_shared_chat_session "-framework AppKit" "-framework SwiftUI"
    "-framework UserNotifications")
  set_target_properties(apptraverse_shared_chat_macos_local_acceptance PROPERTIES
    LINKER_LANGUAGE OBJCXX)
  if(CMAKE_CONFIGURATION_TYPES OR CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_executable(apptraverse_shared_chat_ui_checkpoint_local_test EXCLUDE_FROM_ALL
      ../chat_ui_checkpoint_test.cpp)
    target_link_libraries(apptraverse_shared_chat_ui_checkpoint_local_test PRIVATE
      apptraverse_shared_chat_apple_fixture)
  endif()
  add_executable(apptraverse_shared_chat_latency_worker EXCLUDE_FROM_ALL ../../../tests/shared_chat_latency_worker.cpp)
  target_link_libraries(apptraverse_shared_chat_latency_worker PRIVATE apptraverse_shared_chat_session apptraverse_shared_aether)
endif()

set(_push_plist Contents/Info.plist)
include(${PROJECT_SOURCE_DIR}/cmake/apple_chat_push.cmake)
