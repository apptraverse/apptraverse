cmake_minimum_required(VERSION 3.20)

# Keep the historical CRT default while honoring explicit packaging choices.
# Set before project() so CMP0091 initializes dependencies consistently too.
if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:DebugDLL>")
endif()

project(AppTraverse
  VERSION 0.1.0
  LANGUAGES CXX C
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(APPTRAVERSE_SERVICE_GATEWAY "Use explicit native service identities and trusted WORK checks" OFF)
if(APPTRAVERSE_SERVICE_GATEWAY)
  if(EMSCRIPTEN OR ANDROID OR IOS)
    message(FATAL_ERROR "Service gateways require a native host")
  endif()
  set(APPTRAVERSE_BUILD_AETHER_LINK ON CACHE BOOL "" FORCE)
  set(APPTRAVERSE_AETHER_NATIVE_WEBSOCKET ON CACHE BOOL "" FORCE)
  set(AE_SODIUM_ONLY ON CACHE BOOL "" FORCE)
  set(APPTRAVERSE_AETHER_USER_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/cmake/aether_service_config.h"
      CACHE FILEPATH "Service profile" FORCE)
  set(USER_CONFIG "${APPTRAVERSE_AETHER_USER_CONFIG}")
endif()
get_filename_component(_aether_config_name "${APPTRAVERSE_AETHER_USER_CONFIG}" NAME)
if(WIN32 AND MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4 AND
   _aether_config_name STREQUAL "shared_aether_ipv4_cloud_config.h")
  set(APPTRAVERSE_MINIMUM_WINDOWS_X86 ON)
  set(APPTRAVERSE_ENABLE_TELEMETRY OFF)
  set(APPTRAVERSE_CHAT_IPV4_MINIMUM ON)
endif()
include(cmake/apptraverse_minimum_size.cmake)

# Emscripten pthreads require atomics/bulk-memory on every TU that ends up in
# a -pthread link. Apply once for the whole tree (including aether-objects).
if(EMSCRIPTEN)
  add_compile_options(-pthread)
  add_link_options(-pthread)
endif()

option(APPTRAVERSE_BUILD_SHARED_NODE_CHAT
  "Build the native SharedNode chat over Aether" OFF)
option(APPTRAVERSE_BUILD_MANAGED_SHARED_NODE
  "Build the Linux SharedNode IPC adapter and headless managed chat" OFF)
option(APPTRAVERSE_BUILD_WIN32_CHAT_FIXTURES
  "Enable offline Windows chat tests without the transport SDK" OFF)
option(APPTRAVERSE_BUILD_SHARED_EDITOR
  "Build the native SharedNode collaborative editor model" OFF)
option(APPTRAVERSE_BUILD_BOOK_ORDERS
  "Build the native Book Order Management application" OFF)
# Chat exercises many native text updates; verbose per-object Debug diagnostics
# are opt-in. Preserve an explicit consumer override and all Debug codegen flags.
if((APPTRAVERSE_BUILD_SHARED_NODE_CHAT OR APPTRAVERSE_BUILD_MANAGED_SHARED_NODE)
    AND NOT DEFINED AE_NO_DEBUG_LOG)
  set(AE_NO_DEBUG_LOG ON CACHE BOOL "Disable verbose per-object Debug diagnostics")
endif()

include(cmake/CPM.cmake)
include(cmake/aether_version.cmake)
include(cmake/apptraverse_compile_policy.cmake)
include(cmake/apple_min_size.cmake)

# Quiet Aether telemetry unless the caller passes USER_CONFIG.
if(NOT USER_CONFIG OR USER_CONFIG STREQUAL "")
  get_filename_component(_apptraverse_aether_user_config
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/aether_user_config.h"
    ABSOLUTE)
  set(USER_CONFIG "${_apptraverse_aether_user_config}"
      CACHE PATH "Path to user provided configuration header file" FORCE)
endif()

# Fetch dependncies
# For using CPM.cmake projects with external package managers, such as conan or vcpkg,
# setting the variable CPM_USE_LOCAL_PACKAGES will make CPM.cmake try to add a package through
# find_package first, and add it from source if it doesn't succeed.
# It is possible to override the consumer's dependency with the version by supplying
# the CMake option CPM_<dependency name>_SOURCE set to the absolute path of the local library.
# All dependencies must be EXCLUDE_FROM_ALL FALSE to make them install together with the apptraverse.
# To avoid extra downloads it is recommend to set the CPM_SOURCE_CACHE environmental variable
# Also it required to used PATCHES
#
if (NOT CPM_SOURCE_CACHE)
  set(CPM_SOURCE_CACHE "${CMAKE_CURRENT_BINARY_DIR}/cpm.cache")
endif()

CPMAddPackage(
  NAME aether-miscpp
  GITHUB_REPOSITORY aethernetio/aether-miscpp
  GIT_TAG ${APPTRAVERSE_AETHER_MISCPP_GIT_TAG}
  EXCLUDE_FROM_ALL NO
  OPTIONS
    "AE_INSTALL OFF"
    "AE_BUILD_TESTS OFF"
)
# Resolve the application-owned numeric revision before telemetry/SDK request it.
CPMAddPackage(
  NAME ae-numeric
  GITHUB_REPOSITORY aethernetio/aethernet-numeric
  GIT_TAG ${APPTRAVERSE_AETHER_NUMERIC_GIT_TAG}
  OPTIONS "AE_NUMERIC_INSTALL OFF" "AE_BUILD_TESTS OFF"
)
CPMAddPackage(
  NAME aether-tele
  GITHUB_REPOSITORY aethernetio/aether-tele
  GIT_TAG ${APPTRAVERSE_AETHER_TELE_GIT_TAG}
  EXCLUDE_FROM_ALL NO
  OPTIONS
    "AE_TELE_INSTALL OFF"
    "AE_TELE_BUILD_TESTS OFF"
)
option(APPTRAVERSE_ENABLE_TELEMETRY "Compile AppTraverse and object-system telemetry" ON)
if(NOT APPTRAVERSE_ENABLE_TELEMETRY)
  add_compile_definitions(APPTRAVERSE_TELEMETRY_DISABLED=1)
endif()
set(AE_OBJECTS_RAW_TELE ${APPTRAVERSE_ENABLE_TELEMETRY} CACHE BOOL
    "Route object-system telemetry through its independent raw space" FORCE)
CPMAddPackage(
  NAME aether-objects
  GITHUB_REPOSITORY aethernetio/aether-objects
  GIT_TAG ${APPTRAVERSE_AETHER_OBJECTS_GIT_TAG}
  EXCLUDE_FROM_ALL NO
  PATCHES ${APPTRAVERSE_AETHER_OBJECTS_PATCHES}
  OPTIONS
    "AE_INSTALL OFF"
    "AE_BUILD_TESTS OFF"
)

# Compile the object implementation with the portable model policy without
# exporting that policy back into independent SDK targets. Header-only miscpp
# inherits the policy from AppTraverse consumers that actually compile it.
get_target_property(_objects_target aether::objects ALIASED_TARGET)
if(NOT _objects_target)
  set(_objects_target aether::objects)
endif()
target_link_libraries(${_objects_target} PRIVATE apptraverse_compile_policy)

option(APPTRAVERSE_BUILD_EXAMPLES
  "Build the window catalog and minimal application" ON)
option(APPTRAVERSE_SHARED_NODE_TESTS_ONLY
  "Configure only SharedNode headless acceptance tests" OFF)
option(APPTRAVERSE_BUILD_UPDATE_LAB "Build the persistent S1/device update example" OFF)
option(APPTRAVERSE_BUILD_CALENDAR_DEMO "Build the native Google Calendar example" OFF)
option(APPTRAVERSE_BUILD_TERMEMO "Build the native command library example" OFF)
option(APPTRAVERSE_BUILD_LEGACY_EXAMPLES
  "Build historical demos (main window, dynamic objects) and their tests" OFF)
option(APPTRAVERSE_BUILD_LINUX_GUI "Build Linux GTK hosts and native GUI tests" ON)
add_library(apptraverse STATIC
  src/object_storage_compression.cpp
  src/connection_state.cpp
  src/connection_hub.cpp
  src/connection_runtime.cpp
  src/process_services.cpp
  src/apptraverse.cpp
  src/object_registration.cpp
  src/noninteractive_crt.cpp
  src/client_local_state.cpp
  src/single_file_user_storage.cpp
  src/directory_domain_storage.cpp
  src/overlay_domain_storage.cpp
  src/embedded_distilled_domain.cpp
  src/distilled_domain_export.cpp
  src/distilled_supply_package.cpp
  src/partitioned_model_domain_storage.cpp
  src/model_object_proxy.cpp
  src/object_serialization.cpp
  src/graph_walk_registry.cpp
  src/object_clone.cpp
  src/node_history.cpp
  src/ui_mirror.cpp
  src/model_runtime.cpp
  src/application_model_runtime.cpp
  src/application_ui_session.cpp
  src/graph_mirror.cpp
  src/closed_event_graph.cpp
  src/ui/ui_localization_string.cpp
  src/ui/ui_locale_settings.cpp
  src/ui/ui_window.cpp
  src/ui/ui_desktop_window.cpp
  src/ui/ui_text_control.cpp
  src/ui/ui_push_button.cpp
  src/ui/ui_push_button_presenter.cpp
  src/ui/ui_list_container.cpp
  src/ui/ui_presenters.cpp
  src/ui/ui_window_presenter.cpp
  src/ui/ui_constraint_layout.cpp
  src/ui/ui_layout_state.cpp
  src/ui/ui_device_state.cpp
  src/ui/ui_registration.cpp
  src/ui/ui_control_registration.cpp
  src/ui/ui_list_row_presenter_registration.cpp
)
target_include_directories(apptraverse PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(apptraverse PUBLIC
  aether::objects aether::miscpp aether::tele apptraverse_compile_policy)
target_compile_features(apptraverse PUBLIC cxx_std_20)
include(cmake/apptraverse_storage_codecs.cmake)
set_source_files_properties(
  src/object_storage_compression.cpp src/single_file_user_storage.cpp
  PROPERTIES COMPILE_DEFINITIONS "APPTRAVERSE_OBJECT_USER_CONFIG=\"${USER_CONFIG}\"")
target_link_libraries(apptraverse PRIVATE apptraverse_storage_codecs)

# SharedNode is an explicitly linked headless extension. Existing application
# registrations and native hosts do not acquire replication/runtime objects.
add_library(apptraverse_shared_node STATIC EXCLUDE_FROM_ALL
  src/shared_node.cpp
  src/shared_graph.cpp
  src/shared_sync.cpp
  src/memory_link.cpp
  src/p2p_message_fragments.cpp
)
target_link_libraries(apptraverse_shared_node PUBLIC apptraverse)

add_library(apptraverse_managed_ipc STATIC EXCLUDE_FROM_ALL src/managed_ipc.cpp)
target_link_libraries(apptraverse_managed_ipc PUBLIC apptraverse)

option(APPTRAVERSE_BUILD_AETHER_LINK
  "Build the opt-in SharedNode Aether transport and headless cloud worker" ${APPTRAVERSE_BUILD_BOOK_ORDERS})
option(APPTRAVERSE_BUILD_MANAGED_HOSTING "Build the Linux Managed Hosting Æther client" OFF)
if(APPTRAVERSE_BUILD_MANAGED_HOSTING AND
   (NOT APPTRAVERSE_BUILD_AETHER_LINK OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux"))
  message(FATAL_ERROR "Managed Hosting requires Linux and APPTRAVERSE_BUILD_AETHER_LINK=ON")
endif()
include(CTest)
if(NOT TARGET apptraverse_application_profile OR APPTRAVERSE_MAILBOX_SERVICE_UID)
  include(cmake/offline_mailbox.cmake)
endif()
option(APPTRAVERSE_BUILD_TELEMETRY_LINK "Build the Telemetry CLI Æther transport" OFF)
option(APPTRAVERSE_BUILD_STATE_COPY "Build the Snapshots client CLI" OFF)
if(APPTRAVERSE_BUILD_STATE_COPY AND NOT APPTRAVERSE_BUILD_AETHER_LINK)
  message(FATAL_ERROR "Snapshots requires APPTRAVERSE_BUILD_AETHER_LINK=ON")
endif()
if(APPTRAVERSE_BUILD_AETHER_LINK)
  if(APPTRAVERSE_BUILD_UPDATE_LAB AND NOT APPTRAVERSE_AETHER_USER_CONFIG)
    set(APPTRAVERSE_AETHER_USER_CONFIG
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/update_lab_aether_config.h"
      CACHE FILEPATH "Aether transport configuration for UpdateLab")
  endif()
  include(cmake/shared_aether.cmake)
  apptraverse_add_shared_aether()
  if(APPTRAVERSE_BUILD_STATE_COPY)
    add_subdirectory(services/state_copy)
  endif()
  if(APPTRAVERSE_BUILD_MANAGED_HOSTING)
    add_executable(apptraverse_hosting_aether services/managed_hosting/aether_gateway.cpp)
    target_link_libraries(apptraverse_hosting_aether PRIVATE apptraverse_shared_aether)
  endif()
  # A combined USER_CONFIG can include SDK configuration constants. Make
  # those headers available to the codec reader without a transport dependency.
  get_target_property(_apptraverse_sdk_source apptraverse_shared_aether
    APPTRAVERSE_SDK_SOURCE_DIR)
  set_property(SOURCE src/object_storage_compression.cpp src/single_file_user_storage.cpp APPEND PROPERTY
    INCLUDE_DIRECTORIES "${_apptraverse_sdk_source}")
  if(MSVC)
    # The pinned SDK's numeric header triggers C4702 in template
    # instantiations; its /WX turns that compiler diagnostic into a build stop.
    target_compile_options(aether PRIVATE /wd4702)
  endif()
  if(EMSCRIPTEN AND APPTRAVERSE_MINIMUM_64)
    # The pinned SDK's -Werror treats variables used only by Debug asserts as
    # release failures. Keep its diagnostics visible in the Web size build.
    target_compile_options(aether PRIVATE -Wno-error)
  endif()
  if((WIN32 OR (APPLE AND NOT IOS)) AND BUILD_TESTING)
    add_executable(apptraverse_push_live_probe EXCLUDE_FROM_ALL services/push/tests/live_probe.cpp)
    target_link_libraries(apptraverse_push_live_probe PRIVATE apptraverse_shared_chat_session apptraverse_shared_aether)
  endif()
endif()

if(APPTRAVERSE_BUILD_TELEMETRY_LINK)
  add_subdirectory(services/telemetry)
endif()

add_library(apptraverse_shared_chat_session STATIC EXCLUDE_FROM_ALL src/chat_session.cpp)
target_link_libraries(apptraverse_shared_chat_session PUBLIC apptraverse_shared_node)
option(APPTRAVERSE_CHAT_ROOM_LAYER_V1 "Build the additive chat room checkpoint fixture" OFF)
if(APPTRAVERSE_CHAT_ROOM_LAYER_V1)
  target_compile_definitions(apptraverse_shared_chat_session PRIVATE APPTRAVERSE_CHAT_ROOM_LAYER_V1)
endif()
if(APPTRAVERSE_BUILD_MANAGED_SHARED_NODE)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "The managed SharedNode demo requires Linux")
  endif()
  foreach(chat_target IN ITEMS shared_node_chat_managed shared_node_chat_managed_v2)
    add_executable(${chat_target} examples/shared_node_chat/main_managed.cpp)
    target_link_libraries(${chat_target} PRIVATE
      apptraverse_shared_chat_session apptraverse_managed_ipc)
  endforeach()
  target_compile_definitions(shared_node_chat_managed_v2 PRIVATE
    APPTRAVERSE_MANAGED_CHAT_REACTIONS)
endif()
set(APPTRAVERSE_CHAT_SUPPLY_HEADER "" CACHE FILEPATH "Chat supply prepared by the Debug exporter")
if(APPTRAVERSE_CHAT_SUPPLY_HEADER)
  if(NOT EXISTS "${APPTRAVERSE_CHAT_SUPPLY_HEADER}")
    message(FATAL_ERROR "Chat supply header does not exist: ${APPTRAVERSE_CHAT_SUPPLY_HEADER}")
  endif()
  target_compile_definitions(apptraverse_shared_chat_session PRIVATE
    APPTRAVERSE_CHAT_DISTILLATION=0
    "APPTRAVERSE_CHAT_EMBEDDED_HEADER=\"${APPTRAVERSE_CHAT_SUPPLY_HEADER}\"")
else()
  target_compile_definitions(apptraverse_shared_chat_session PRIVATE
    "APPTRAVERSE_CHAT_DISTILLATION=$<IF:$<CONFIG:Debug>,1,0>")
  add_executable(apptraverse_chat_supply_exporter EXCLUDE_FROM_ALL
    examples/shared_node_chat/export_chat_supply.cpp)
  target_link_libraries(apptraverse_chat_supply_exporter PRIVATE apptraverse_shared_chat_session)
endif()

if(ANDROID)
  # noninteractive_crt.cpp reports fatal errors through the Android log API.
  target_link_libraries(apptraverse PUBLIC log)
endif()

if(WIN32)
  target_compile_definitions(apptraverse PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
  add_library(apptraverse_win32_support STATIC src/platform/windows/win32_fatal.cpp)
  target_link_libraries(apptraverse_win32_support PUBLIC apptraverse)
  add_library(apptraverse_network_windows STATIC src/platform/windows/win_network_observer.cpp)
  target_link_libraries(apptraverse_network_windows PUBLIC apptraverse_win32_support ole32 uuid)
  add_library(apptraverse_ui_windows STATIC
    src/platform/windows/win_ui_environment.cpp
    src/platform/windows/win_ui_utf8.cpp
    src/platform/windows/win_ui_frame.cpp
    src/platform/windows/win_notification_area.cpp
    src/platform/windows/win_ui_native_push_button.cpp
    src/platform/windows/win_ui_text_control_presenter.cpp
    src/platform/windows/win_ui_push_button_presenter.cpp
    src/platform/windows/win_ui_presenters.cpp
    src/platform/windows/win_ui_registration.cpp
    src/platform/windows/win_ui_control_registration.cpp
    src/platform/windows/win_window_registration.cpp
    src/platform/windows/win_application_message_host.cpp
    src/platform/windows/win_application_loading_window.cpp
    src/platform/windows/win_application_host.cpp
  )
  target_link_libraries(apptraverse_ui_windows PUBLIC
    apptraverse apptraverse_win32_support user32 gdi32 comctl32 oleacc ole32 uuid shell32)
endif()

# Android presenter classes without their JNI Views: the build-host exporter
# distills the Android MinimalApp supply from these.
option(APPTRAVERSE_ANDROID_TEXT_CONTROLS
  "Include the Android text-control presenter and native View adapter" ON)
add_library(apptraverse_ui_android_presenters STATIC
  src/platform/android/android_ui_presenters.cpp
  src/platform/android/android_ui_registration.cpp
  src/platform/android/android_ui_window_presenter_host.cpp
)
if(APPTRAVERSE_ANDROID_TEXT_CONTROLS)
  target_sources(apptraverse_ui_android_presenters PRIVATE
    src/platform/android/android_ui_text_presenter.cpp
    src/platform/android/android_ui_control_registration.cpp)
endif()
target_compile_definitions(apptraverse_ui_android_presenters PUBLIC
  APPTRAVERSE_ANDROID_TEXT_CONTROLS=$<BOOL:${APPTRAVERSE_ANDROID_TEXT_CONTROLS}>)
target_include_directories(apptraverse_ui_android_presenters PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(apptraverse_ui_android_presenters PUBLIC apptraverse)
target_compile_features(apptraverse_ui_android_presenters PUBLIC cxx_std_20)

add_library(apptraverse_ui_ios_presenters STATIC
  src/platform/ios/ios_ui_presenters.cpp
)
target_include_directories(apptraverse_ui_ios_presenters PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(apptraverse_ui_ios_presenters PUBLIC apptraverse)
target_compile_features(apptraverse_ui_ios_presenters PUBLIC cxx_std_20)

if(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
  enable_language(OBJC OBJCXX)
  set(CMAKE_OBJCXX_STANDARD 20)
  set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
  if(NOT CMAKE_Swift_COMPILER)
    execute_process(
      COMMAND xcrun --find swiftc
      OUTPUT_VARIABLE _apptraverse_swiftc_path
      OUTPUT_STRIP_TRAILING_WHITESPACE)
    set(CMAKE_Swift_COMPILER "${_apptraverse_swiftc_path}")
  endif()
  set(CMAKE_Swift_FLAGS "-sdk ${CMAKE_OSX_SYSROOT}")
  # Outside Xcode, Swift needs the deployment version in its target triple.
  if(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND NOT CMAKE_GENERATOR STREQUAL "Xcode" AND
     CMAKE_OSX_DEPLOYMENT_TARGET AND NOT DEFINED CMAKE_Swift_COMPILER_TARGET)
    set(_apptraverse_swift_architectures ${CMAKE_OSX_ARCHITECTURES})
    if(NOT _apptraverse_swift_architectures)
      set(_apptraverse_swift_architectures ${CMAKE_SYSTEM_PROCESSOR})
    endif()
    list(LENGTH _apptraverse_swift_architectures _apptraverse_swift_arch_count)
    if(_apptraverse_swift_arch_count EQUAL 1)
      set(CMAKE_Swift_COMPILER_TARGET
        "${_apptraverse_swift_architectures}-apple-macosx${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif()
  endif()
  enable_language(Swift)

  add_library(apptraverse_ui_macos_presenters STATIC
    src/platform/macos/macos_ui_presenters.cpp
  )
  target_include_directories(apptraverse_ui_macos_presenters PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(apptraverse_ui_macos_presenters PUBLIC apptraverse)
  target_compile_features(apptraverse_ui_macos_presenters PUBLIC cxx_std_20)

  add_library(apptraverse_ui_macos_bridge STATIC
    src/platform/macos/macos_application_bridge.mm
    src/platform/apple/apple_window_layout.mm)
  target_include_directories(apptraverse_ui_macos_bridge PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(apptraverse_ui_macos_bridge PUBLIC
    apptraverse_ui_macos_presenters
    "-framework AppKit"
    "-framework CoreGraphics"
    "-framework Foundation")
  set_source_files_properties(
    src/platform/macos/macos_application_bridge.mm
    src/platform/apple/apple_window_layout.mm
    PROPERTIES COMPILE_FLAGS "-fobjc-arc")
  target_compile_options(apptraverse_ui_macos_bridge PRIVATE
    $<$<COMPILE_LANGUAGE:OBJCXX>:-fno-rtti>
    $<$<COMPILE_LANGUAGE:OBJCXX>:-fno-objc-exceptions>)

  add_library(apptraverse_ui_macos_swift STATIC
    src/platform/apple/AppleConstraintLayout.swift
    src/platform/apple/AppleReadOnlyTranscript.swift
    src/platform/macos/MacApplicationHost.swift
    src/platform/macos/MacNativeWindow.swift
    src/platform/macos/MacRecordWorkspace.swift)
  set_target_properties(apptraverse_ui_macos_swift PROPERTIES
    Swift_MODULE_NAME AppTraverseMacUI)
  target_compile_options(apptraverse_ui_macos_swift PRIVATE
    "SHELL:-I ${CMAKE_CURRENT_SOURCE_DIR}/include/apptraverse/platform/macos"
    "$<$<CONFIG:Debug>:-enable-testing>")
  target_include_directories(apptraverse_ui_macos_swift INTERFACE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include/apptraverse/platform/macos)

  add_library(apptraverse_ui_macos INTERFACE)
  target_link_libraries(apptraverse_ui_macos INTERFACE
    apptraverse_ui_macos_bridge
    apptraverse_ui_macos_swift
    "-framework Foundation"
    "-framework SwiftUI")
  target_link_options(apptraverse_ui_macos INTERFACE
    -L${CMAKE_OSX_SYSROOT}/usr/lib/swift
    -L/usr/lib/swift
    -Wl,-rpath,/usr/lib/swift)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  enable_language(OBJC OBJCXX)
  set(CMAKE_OBJCXX_STANDARD 20)
  set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
  if(NOT CMAKE_Swift_COMPILER)
    execute_process(
      COMMAND xcrun --find swiftc
      OUTPUT_VARIABLE _apptraverse_swiftc_path
      OUTPUT_STRIP_TRAILING_WHITESPACE)
    set(CMAKE_Swift_COMPILER "${_apptraverse_swiftc_path}")
  endif()
  set(CMAKE_Swift_FLAGS "-sdk ${CMAKE_OSX_SYSROOT}")
  # A simulator target cannot be linked into a physical-device application.
  string(TOLOWER "${CMAKE_OSX_SYSROOT}" _apptraverse_ios_sysroot)
  if(_apptraverse_ios_sysroot MATCHES "iphonesimulator")
    set(_apptraverse_ios_swift_platform iphonesimulator)
    set(_apptraverse_ios_target_suffix -simulator)
    set(_apptraverse_ios_bundle_platform iPhoneSimulator)
  else()
    set(_apptraverse_ios_swift_platform iphoneos)
    set(_apptraverse_ios_target_suffix "")
    set(_apptraverse_ios_bundle_platform iPhoneOS)
  endif()
  set(CMAKE_Swift_COMPILER_TARGET
    ${CMAKE_OSX_ARCHITECTURES}-apple-ios${CMAKE_OSX_DEPLOYMENT_TARGET}${_apptraverse_ios_target_suffix})
  enable_language(Swift)

  add_library(apptraverse_ui_ios_bridge STATIC
    src/platform/ios/ios_application_bridge.mm
    src/platform/apple/apple_window_layout.mm)
  target_include_directories(apptraverse_ui_ios_bridge PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(apptraverse_ui_ios_bridge PUBLIC
    apptraverse_ui_ios_presenters
    "-framework Foundation")
  set_source_files_properties(
    src/platform/ios/ios_application_bridge.mm
    src/platform/apple/apple_window_layout.mm
    PROPERTIES COMPILE_FLAGS "-fobjc-arc")
  target_compile_options(apptraverse_ui_ios_bridge PRIVATE
    $<$<COMPILE_LANGUAGE:OBJCXX>:-fno-rtti>
    $<$<COMPILE_LANGUAGE:OBJCXX>:-fno-objc-exceptions>)

  add_library(apptraverse_ui_ios_swift STATIC
    src/platform/apple/AppleConstraintLayout.swift
    src/platform/apple/AppleReadOnlyTranscript.swift
    src/platform/ios/IosApplicationHost.swift
    src/platform/ios/IosSuspensionAssertion.swift)
  set_target_properties(apptraverse_ui_ios_swift PROPERTIES
    Swift_MODULE_NAME AppTraverseIosUI)
  target_compile_options(apptraverse_ui_ios_swift PRIVATE
    "SHELL:-I ${CMAKE_CURRENT_SOURCE_DIR}/include/apptraverse/platform/ios"
    "$<$<OR:$<CONFIG:Debug>,$<BOOL:${APPTRAVERSE_BUILD_IOS_ACCEPTANCE}>>:-enable-testing>")
  target_include_directories(apptraverse_ui_ios_swift INTERFACE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include/apptraverse/platform/ios)

  add_library(apptraverse_ui_ios INTERFACE)
  target_link_libraries(apptraverse_ui_ios INTERFACE
    apptraverse_ui_ios_bridge
    apptraverse_ui_ios_swift
    "-framework UIKit"
    "-framework Foundation"
    "-framework SwiftUI")
  get_filename_component(_ios_swift_bin_dir ${CMAKE_Swift_COMPILER} DIRECTORY)
  set(_ios_swift_runtime_dir ${_ios_swift_bin_dir}/../lib/swift/${_apptraverse_ios_swift_platform})
  target_link_options(apptraverse_ui_ios INTERFACE
    -L${CMAKE_OSX_SYSROOT}/usr/lib/swift
    -L${_ios_swift_runtime_dir}
    -Wl,-rpath,/usr/lib/swift)
endif()

if(ANDROID)
  add_library(apptraverse_ui_android STATIC
    src/platform/android/android_jni_util.cpp
    src/platform/android/android_ui_bridge.cpp
    src/platform/android/android_application_host.cpp
    src/platform/android/android_ui_layout_scale.cpp
    src/platform/android/android_ui_window_presenter.cpp
    src/platform/android/android_ui_push_button_presenter.cpp
    src/platform/android/android_ui_list_presenter.cpp
  )
  if(APPTRAVERSE_ANDROID_TEXT_CONTROLS)
    target_sources(apptraverse_ui_android PRIVATE
      src/platform/android/android_ui_text_control_presenter.cpp)
  endif()
  target_include_directories(apptraverse_ui_android PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/android)
  target_link_libraries(apptraverse_ui_android PUBLIC
    apptraverse_ui_android_presenters apptraverse log)
  target_compile_features(apptraverse_ui_android PUBLIC cxx_std_20)
endif()

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND
    APPTRAVERSE_BUILD_LINUX_GUI)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)
  pkg_check_modules(X11 IMPORTED_TARGET x11)
  add_library(apptraverse_ui_linux STATIC
    src/platform/linux/linux_fatal.cpp
    src/platform/linux/linux_application_host.cpp
    src/platform/linux/linux_desktop_window_stack.cpp
    src/platform/linux/linux_ui_client_mount.cpp
    src/platform/linux/linux_ui_window_presenter.cpp
    src/platform/linux/linux_ui_list_presenter.cpp
    src/platform/linux/linux_ui_text_control_presenter.cpp
    src/platform/linux/linux_ui_push_button_presenter.cpp
    src/platform/linux/linux_ui_registration.cpp
    src/platform/linux/linux_ui_control_registration.cpp
  )
  target_include_directories(apptraverse_ui_linux PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(apptraverse_ui_linux PUBLIC apptraverse PkgConfig::GTK3)
  if(TARGET PkgConfig::X11)
    target_link_libraries(apptraverse_ui_linux PUBLIC PkgConfig::X11)
  endif()
  target_compile_features(apptraverse_ui_linux PUBLIC cxx_std_20)
endif()

if(EMSCRIPTEN)
  add_library(apptraverse_ui_web STATIC
    src/platform/web/web_ui_dom_em.cpp
    src/platform/web/web_ui_window_presenter.cpp
    src/platform/web/web_ui_push_button_presenter.cpp
    src/platform/web/web_ui_list_presenter.cpp
    src/platform/web/web_ui_text_control_presenter.cpp
    src/platform/web/web_application_host.cpp
    src/platform/web/web_idbfs.cpp
    src/platform/web/web_ui_registration.cpp
    src/platform/web/web_ui_window_control_registration.cpp
  )
  target_include_directories(apptraverse_ui_web PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(apptraverse_ui_web PUBLIC apptraverse)
  target_compile_definitions(apptraverse_ui_web PUBLIC
    EMSCRIPTEN_HAS_UNBOUND_TYPE_NAMES=0)
  target_compile_options(apptraverse_ui_web PRIVATE
    -pthread -fno-rtti -fno-exceptions)
endif()

set(_apptraverse_surfaces_common_sources
  src/surfaces/surfaces_model.cpp
  src/surfaces/surfaces_localization.cpp
  src/surfaces/surfaces_registration.cpp
  src/surfaces/desktop_surface_presenter.cpp
  src/surfaces/surface_window_presenter.cpp
  src/surfaces/surface_button_presenter.cpp
  src/surfaces/surface_language_button_presenter.cpp
  src/surfaces/surfaces_chrome_wiring.cpp
  src/surfaces/surfaces_presentation_size_queue.cpp
)

function(apptraverse_add_surfaces_library target revision)
  set(_sources ${_apptraverse_surfaces_common_sources})
  if(revision EQUAL 1)
    list(APPEND _sources src/surfaces/surfaces_v1_hooks_impl.cpp)
  endif()
  add_library(${target} STATIC ${_sources})
  target_link_libraries(${target} PUBLIC apptraverse)
  target_include_directories(${target} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
  )
  target_compile_features(${target} PUBLIC cxx_std_20)
  target_compile_definitions(${target} PUBLIC
    APPTRAVERSE_SURFACE_DEMO_REVISION=${revision})
  if(MSVC)
    target_compile_options(${target} PRIVATE /bigobj)
  endif()
endfunction()

apptraverse_add_surfaces_library(apptraverse_surfaces 0)
apptraverse_add_surfaces_library(apptraverse_surfaces_v1 1)

if(WIN32)
  function(apptraverse_add_surfaces_windows_library target surfaces_lib)
    add_library(${target} STATIC
      src/platform/windows/surfaces_win_presenters.cpp
      src/platform/windows/surfaces_win32_z_order.cpp
      src/platform/windows/surfaces_win_registration.cpp
    )
    target_link_libraries(${target} PUBLIC
      ${surfaces_lib}
      apptraverse_ui_windows
      user32
      gdi32
    )
    target_include_directories(${target} PUBLIC
      ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_compile_features(${target} PUBLIC cxx_std_20)
  endfunction()

  apptraverse_add_surfaces_windows_library(apptraverse_surfaces_windows
    apptraverse_surfaces)
  apptraverse_add_surfaces_windows_library(apptraverse_surfaces_windows_v1
    apptraverse_surfaces_v1)
endif()

include(cmake/desktop_profiles.cmake)

if(APPTRAVERSE_BUILD_LEGACY_EXAMPLES)
  add_subdirectory(examples/main_window_runtime_demo)
  add_subdirectory(examples/dynamic_objects_demo)
endif()

if(APPTRAVERSE_BUILD_EXAMPLES OR (BUILD_TESTING AND NOT APPTRAVERSE_SHARED_NODE_TESTS_ONLY))
  add_subdirectory(examples/window_catalog)
endif()

if(APPTRAVERSE_BUILD_EXAMPLES OR (BUILD_TESTING AND NOT APPTRAVERSE_SHARED_NODE_TESTS_ONLY))
  add_subdirectory(examples/minimal_app)
endif()

include(CTest)
if(APPTRAVERSE_BUILD_TERMEMO)
  add_subdirectory(examples/termemo)
endif()
if(APPTRAVERSE_BUILD_CALENDAR_DEMO AND (WIN32 OR TARGET apptraverse_ui_linux))
  add_subdirectory(examples/calendar_demo)
endif()
if(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND APPTRAVERSE_BUILD_CALENDAR_DEMO)
  add_subdirectory(examples/calendar_demo/macos)
endif()
if(APPTRAVERSE_BUILD_SHARED_EDITOR)
  add_subdirectory(examples/shared_editor)
endif()
if(APPTRAVERSE_BUILD_BOOK_ORDERS)
  add_subdirectory(examples/book_orders)
endif()
if(APPTRAVERSE_BUILD_UPDATE_LAB)
  if(NOT APPTRAVERSE_BUILD_AETHER_LINK)
    message(FATAL_ERROR "UpdateLab requires APPTRAVERSE_BUILD_AETHER_LINK")
  endif()
  add_subdirectory(examples/update_lab)
endif()
if(APPTRAVERSE_BUILD_SHARED_NODE_CHAT)
  if(NOT APPTRAVERSE_BUILD_AETHER_LINK)
    message(FATAL_ERROR "SharedNode chat requires APPTRAVERSE_BUILD_AETHER_LINK")
  endif()
  add_subdirectory(examples/shared_node_chat)
elseif(WIN32 AND BUILD_TESTING AND APPTRAVERSE_BUILD_WIN32_CHAT_FIXTURES)
  add_subdirectory(examples/shared_node_chat EXCLUDE_FROM_ALL)
endif()
if(APPTRAVERSE_BUILD_AETHER_LINK AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT IOS)
  add_subdirectory(examples/shared_text)
endif()
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
