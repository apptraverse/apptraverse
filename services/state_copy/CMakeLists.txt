# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(StateCopy LANGUAGES CXX)
  include(CTest)
endif()
find_package(SQLite3 3.24 REQUIRED)
add_library(apptraverse_state_copy_store STATIC store.cpp)
target_compile_features(apptraverse_state_copy_store PUBLIC cxx_std_20)
target_link_libraries(apptraverse_state_copy_store PRIVATE SQLite::SQLite3)

if(TARGET apptraverse_shared_aether)
  add_executable(apptraverse_state_copy main.cpp)
  target_link_libraries(apptraverse_state_copy PRIVATE
    apptraverse_state_copy_store apptraverse_shared_aether)
endif()

if(BUILD_TESTING)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_executable(apptraverse_state_copy_local tests/local_driver.cpp)
  target_link_libraries(apptraverse_state_copy_local PRIVATE apptraverse_state_copy_store)
  add_test(NAME apptraverse_state_copy_contract
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/acceptance.py"
            "$<TARGET_FILE:apptraverse_state_copy_local>")
endif()
