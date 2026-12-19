# Swift must use the same device/simulator SDK as the C++ backend.
if(CMAKE_OSX_SYSROOT MATCHES "[Ii][Pp]hone[Ss]imulator")
  set(_apptraverse_ios_swift_platform iphonesimulator)
  set(_apptraverse_ios_swift_target_suffix "-simulator")
else()
  set(_apptraverse_ios_swift_platform iphoneos)
  set(_apptraverse_ios_swift_target_suffix "")
endif()

set_source_files_properties(../apple/ChatBridge.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc -fno-objc-exceptions")
add_library(apptraverse_chat_ios_bridge STATIC ../apple/ChatBridge.mm)
target_link_libraries(apptraverse_chat_ios_bridge PRIVATE apptraverse_shared_chat_ui
  apptraverse_ui_ios_bridge "-framework Foundation")
add_library(apptraverse_chat_ios_swift STATIC ../apple/ChatPush.swift ../apple/ChatPresenter.swift ChatMain.swift)
set_target_properties(apptraverse_chat_ios_swift PROPERTIES Swift_MODULE_NAME ChatIos)
target_link_libraries(apptraverse_chat_ios_swift PRIVATE apptraverse_ui_ios)
target_include_directories(apptraverse_chat_ios_swift PRIVATE
  "${PROJECT_SOURCE_DIR}/include"
  "${PROJECT_SOURCE_DIR}/include/apptraverse/platform/ios")
target_compile_options(apptraverse_chat_ios_swift PRIVATE
  "SHELL:-import-objc-header ${CMAKE_CURRENT_SOURCE_DIR}/../apple/ChatBridge.h")
add_executable(shared_node_chat MACOSX_BUNDLE ../macos/link.mm)
set_target_properties(shared_node_chat PROPERTIES
  LINKER_LANGUAGE OBJCXX
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
  MACOSX_BUNDLE_BUNDLE_NAME "SharedNode Chat"
  MACOSX_BUNDLE_GUI_IDENTIFIER org.apptraverse.SharedNodeChat.ios
  MACOSX_BUNDLE_SHORT_VERSION_STRING "0.1"
  MACOSX_BUNDLE_BUNDLE_VERSION "1")
target_link_libraries(shared_node_chat PRIVATE apptraverse_chat_ios_swift
  apptraverse_chat_ios_bridge apptraverse_shared_chat_session "-framework UIKit" "-framework SwiftUI" "-framework UserNotifications")
get_filename_component(_swift_bin_dir ${CMAKE_Swift_COMPILER} DIRECTORY)
target_link_options(shared_node_chat PRIVATE
  -L${CMAKE_OSX_SYSROOT}/usr/lib/swift
  -L${_swift_bin_dir}/../lib/swift/${_apptraverse_ios_swift_platform}
  -Wl,-rpath,/usr/lib/swift)

if(BUILD_TESTING)
  include("${CMAKE_CURRENT_SOURCE_DIR}/../apple/LocalFixture.cmake")
  apptraverse_add_shared_chat_apple_fixture(ios)
  add_executable(apptraverse_shared_chat_ios_local_acceptance MACOSX_BUNDLE
    EXCLUDE_FROM_ALL ../macos/link.mm)
  set_target_properties(apptraverse_shared_chat_ios_local_acceptance PROPERTIES
    LINKER_LANGUAGE OBJCXX
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
    MACOSX_BUNDLE_BUNDLE_NAME "SharedNode Chat Acceptance"
    MACOSX_BUNDLE_GUI_IDENTIFIER org.apptraverse.SharedNodeChat.ios.acceptance
    MACOSX_BUNDLE_SHORT_VERSION_STRING "0.1"
    MACOSX_BUNDLE_BUNDLE_VERSION "1")
  target_link_libraries(apptraverse_shared_chat_ios_local_acceptance PRIVATE
    apptraverse_chat_ios_swift apptraverse_chat_ios_fixture_bridge
    apptraverse_shared_chat_session "-framework UIKit" "-framework SwiftUI"
    "-framework UserNotifications")
  target_link_options(apptraverse_shared_chat_ios_local_acceptance PRIVATE
    -L${CMAKE_OSX_SYSROOT}/usr/lib/swift
    -L${_swift_bin_dir}/../lib/swift/${_apptraverse_ios_swift_platform}
    -Wl,-rpath,/usr/lib/swift)
endif()

set(_push_plist Info.plist)
include(${PROJECT_SOURCE_DIR}/cmake/apple_chat_push.cmake)
