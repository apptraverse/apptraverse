include_guard(GLOBAL)

function(_apptraverse_profile_uid field)
  set(uid "${${field}}")
  string(REPEAT "[0-9a-fA-F]" 4 group)
  if(NOT uid MATCHES "^${group}${group}-${group}-${group}-${group}-${group}${group}${group}$"
     OR uid STREQUAL "00000000-0000-0000-0000-000000000000")
    message(FATAL_ERROR "${field} must be a nonzero Æther UUID")
  endif()
  string(TOLOWER "${uid}" normalized)
  set(${field} "${normalized}" PARENT_SCOPE)
endfunction()

# Invoke once in the application root, before adding the SDK subdirectory.
function(apptraverse_application_profile file)
  if(TARGET apptraverse OR TARGET apptraverse_application_profile)
    message(FATAL_ERROR "Load the application profile once, before adding AppTraverse")
  endif()
  if(CMAKE_CONFIGURATION_TYPES OR NOT CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
    message(FATAL_ERROR "Application profiles require a single-configuration MinSizeRel build")
  endif()

  set(switches AT_SHARED_NODE AT_HOSTING AT_ACCOUNTS AT_SNAPSHOTS)
  set(disabled AT_PUSH AT_OFFLINE_MAILBOX AT_RENDEZVOUS
    AT_TELEMETRY_AETHER AT_TELEMETRY_APPTRAVERSE AT_TELEMETRY_USER)
  set(addresses AT_APPLICATION_SERVICE_UID AT_ACCOUNTS_SERVICE_UID AT_ACCOUNTS_URL
    AT_DISTRIBUTION_PROVIDER_UID AT_SNAPSHOTS_SERVICE_UID)
  set(fields ${switches} ${disabled} ${addresses} AT_DISTRIBUTION)
  foreach(field IN LISTS switches disabled)
    set(${field} OFF)
  endforeach()
  foreach(field IN LISTS addresses)
    set(${field} "")
  endforeach()
  set(AT_DISTRIBUTION off)
  include("${file}")

  get_cmake_property(variables VARIABLES)
  foreach(field IN LISTS variables)
    if(field MATCHES "^AT_" AND NOT field IN_LIST fields)
      message(FATAL_ERROR "Unknown application profile field: ${field}")
    endif()
  endforeach()
  foreach(field IN LISTS switches disabled)
    if(NOT "${${field}}" MATCHES "^(ON|OFF)$")
      message(FATAL_ERROR "${field} must be ON or OFF")
    endif()
    if(field IN_LIST disabled AND ${field})
      message(FATAL_ERROR "${field} is unavailable in this application profile")
    endif()
  endforeach()

  if(AT_HOSTING AND NOT AT_SHARED_NODE)
    message(FATAL_ERROR "AT_HOSTING requires AT_SHARED_NODE")
  endif()
  if(AT_HOSTING)
    _apptraverse_profile_uid(AT_APPLICATION_SERVICE_UID)
  elseif(NOT AT_APPLICATION_SERVICE_UID STREQUAL "")
    message(FATAL_ERROR "AT_APPLICATION_SERVICE_UID requires AT_HOSTING")
  endif()

  if(AT_ACCOUNTS)
    if(NOT AT_ACCOUNTS_URL STREQUAL "")
      if(NOT AT_ACCOUNTS_SERVICE_UID STREQUAL "" OR
         NOT AT_ACCOUNTS_URL MATCHES "^https://[A-Za-z0-9.-]+(:[0-9]+)?(/[A-Za-z0-9._~/-]*)?$")
        message(FATAL_ERROR "AT_ACCOUNTS requires one HTTPS origin or AT_ACCOUNTS_SERVICE_UID")
      endif()
    else()
      _apptraverse_profile_uid(AT_ACCOUNTS_SERVICE_UID)
    endif()
  elseif(NOT AT_ACCOUNTS_URL STREQUAL "" OR NOT AT_ACCOUNTS_SERVICE_UID STREQUAL "")
    message(FATAL_ERROR "Accounts addresses require AT_ACCOUNTS")
  endif()

  if(AT_SNAPSHOTS)
    _apptraverse_profile_uid(AT_SNAPSHOTS_SERVICE_UID)
  elseif(NOT AT_SNAPSHOTS_SERVICE_UID STREQUAL "")
    message(FATAL_ERROR "AT_SNAPSHOTS_SERVICE_UID requires AT_SNAPSHOTS")
  endif()

  if(NOT AT_DISTRIBUTION MATCHES "^(off|download|data|data_and_exe)$")
    message(FATAL_ERROR "AT_DISTRIBUTION must be off, download, data or data_and_exe")
  endif()
  set(AT_UPDATE_LAB OFF)
  set(AT_UPDATE_EXECUTABLE OFF)
  if(AT_DISTRIBUTION MATCHES "^data")
    _apptraverse_profile_uid(AT_DISTRIBUTION_PROVIDER_UID)
    set(AT_UPDATE_LAB ON)
    if(AT_DISTRIBUTION STREQUAL "data_and_exe")
      set(AT_UPDATE_EXECUTABLE ON)
    endif()
  elseif(NOT AT_DISTRIBUTION_PROVIDER_UID STREQUAL "")
    message(FATAL_ERROR "AT_DISTRIBUTION_PROVIDER_UID requires data or data_and_exe")
  endif()

  set(AT_AETHER OFF)
  if(AT_HOSTING OR AT_SNAPSHOTS OR AT_UPDATE_LAB OR NOT AT_ACCOUNTS_SERVICE_UID STREQUAL "")
    set(AT_AETHER ON)
  endif()
  foreach(field IN LISTS fields)
    set(${field} "${${field}}" PARENT_SCOPE)
  endforeach()
  foreach(field AT_AETHER AT_UPDATE_LAB AT_UPDATE_EXECUTABLE)
    set(${field} "${${field}}" PARENT_SCOPE)
  endforeach()

  # The SDK and Æther use older CMake policies for options and cache entries.
  # Keep both scopes consistent when switching profiles in one build directory.
  foreach(option APPTRAVERSE_ENABLE_TELEMETRY APPTRAVERSE_BUILD_TELEMETRY_LINK
      APPTRAVERSE_SHARED_EDITOR_PRODUCT_TELEMETRY APPTRAVERSE_AETHER_NATIVE_WEBSOCKET
      APPTRAVERSE_AETHER_STREAM_HIERARCHY APPTRAVERSE_AETHER_FAULT_PROXY
      APPTRAVERSE_SERVICE_GATEWAY APPTRAVERSE_CHAT_IPV4_MINIMUM
      APPTRAVERSE_BUILD_SHARED_NODE_CHAT APPTRAVERSE_BUILD_SHARED_EDITOR
      APPTRAVERSE_BUILD_BOOK_ORDERS APPTRAVERSE_BUILD_EXAMPLES
      APPTRAVERSE_BUILD_LEGACY_EXAMPLES APPTRAVERSE_BUILD_TERMEMO
      APPTRAVERSE_BUILD_CALENDAR_DEMO APPTRAVERSE_MINIMUM_WINDOWS_X86
      AE_MINIMAL_HYDROGEN AE_ENABLE_STREAM_HIERARCHY AE_SUPPORT_ADAPTIVE_DATAGRAM
      APPTRAVERSE_BUILD_UPDATE_LAB APPTRAVERSE_BUILD_STATE_COPY
      APPTRAVERSE_BUILD_MANAGED_HOSTING APPTRAVERSE_BUILD_MANAGED_SHARED_NODE)
    set(${option} OFF CACHE BOOL "Controlled by application profile" FORCE)
    set(${option} OFF PARENT_SCOPE)
  endforeach()
  set(APPTRAVERSE_MAILBOX_SERVICE_UID "" CACHE STRING "Disabled by application profile" FORCE)
  set(APPTRAVERSE_MAILBOX_SERVICE_UID "" PARENT_SCOPE)
  set(APPTRAVERSE_BUILD_AETHER_LINK ${AT_AETHER} CACHE BOOL "Controlled by application profile" FORCE)
  set(APPTRAVERSE_BUILD_AETHER_LINK ${AT_AETHER} PARENT_SCOPE)
  foreach(option APPTRAVERSE_MINIMUM_64 AE_SODIUM_ONLY AE_NO_DEBUG_LOG)
    set(${option} ON CACHE BOOL "Controlled by application profile" FORCE)
    set(${option} ON PARENT_SCOPE)
  endforeach()
  set(config "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/application_aether_config.h")
  set(APPTRAVERSE_AETHER_USER_CONFIG "${config}" CACHE FILEPATH "Application transport profile" FORCE)
  set(APPTRAVERSE_AETHER_USER_CONFIG "${config}" PARENT_SCOPE)

  set(output "${CMAKE_CURRENT_BINARY_DIR}/application_profile")
  configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/application_profile.h.in"
    "${output}/apptraverse/application_profile.h" @ONLY)
  add_library(apptraverse_application_profile INTERFACE)
  target_include_directories(apptraverse_application_profile INTERFACE "${output}")
  target_compile_features(apptraverse_application_profile INTERFACE cxx_std_20)
  if(AT_AETHER AND AT_SHARED_NODE)
    target_link_libraries(apptraverse_application_profile INTERFACE apptraverse_shared_aether)
  elseif(AT_AETHER)
    target_link_libraries(apptraverse_application_profile INTERFACE aether)
  elseif(AT_SHARED_NODE)
    target_link_libraries(apptraverse_application_profile INTERFACE apptraverse_shared_node)
  endif()
endfunction()
