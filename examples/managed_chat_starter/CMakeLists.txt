cmake_minimum_required(VERSION 3.20)
project(ManagedChatStarter LANGUAGES CXX C)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
  message(FATAL_ERROR "Build this starter on Linux x64 or in an x64 WSL distribution")
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(BUILD_TESTING OFF)
set(APPTRAVERSE_BUILD_EXAMPLES OFF)
set(APPTRAVERSE_BUILD_LINUX_GUI OFF)
set(APPTRAVERSE_BUILD_AETHER_LINK ON)
set(APPTRAVERSE_AETHER_STREAM_HIERARCHY OFF)
set(AE_NO_DEBUG_LOG ON CACHE BOOL "Disable verbose per-object Debug diagnostics")

include(FetchContent)
FetchContent_Declare(AppTraverse
  GIT_REPOSITORY https://github.com/apptraverse/apptraverse.git
  GIT_TAG 9553eceb652fbfead1d925698a602628e8fc0430
)
FetchContent_MakeAvailable(AppTraverse)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  include(CheckCXXCompilerFlag)
  check_cxx_compiler_flag(-frelaxed-template-template-args STARTER_HAS_RELAXED_TEMPLATES)
  if(STARTER_HAS_RELAXED_TEMPLATES)
    target_compile_options(aether PUBLIC -frelaxed-template-template-args)
  endif()
endif()

add_executable(starter_chat client.cpp)
target_link_libraries(starter_chat PRIVATE apptraverse_shared_chat_session apptraverse_shared_aether)
target_compile_definitions(starter_chat PRIVATE APPTRAVERSE_CHAT_DEFAULT_MANAGED_ROOM)

foreach(room IN ITEMS starter_room_v1 starter_room_v2)
  add_executable(${room} shared_node.cpp)
  target_link_libraries(${room} PRIVATE apptraverse_shared_chat_session apptraverse_managed_ipc)
endforeach()
target_compile_definitions(starter_room_v2 PRIVATE APPTRAVERSE_MANAGED_CHAT_REACTIONS)
