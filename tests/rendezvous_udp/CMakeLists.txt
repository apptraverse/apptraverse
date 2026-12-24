cmake_minimum_required(VERSION 3.25)
project(RendezvousUdpProbe LANGUAGES C CXX)

set(SDK_SOURCE "" CACHE PATH "Æther C++ SDK checkout")
if(NOT EXISTS "${SDK_SOURCE}/aether/peer/rendezvous_service.h")
  message(FATAL_ERROR "Set SDK_SOURCE to an Æther C++ SDK checkout")
endif()

set(USER_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/udp-sdk-config.h" CACHE FILEPATH "" FORCE)
set(AE_DISTILLATION ON CACHE BOOL "" FORCE)
set(AE_FILTRATION ON CACHE BOOL "" FORCE)
set(AE_ENABLE_STREAM_HIERARCHY ON CACHE BOOL "" FORCE)
set(AE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(AE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(AE_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(AE_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory("${SDK_SOURCE}" sdk EXCLUDE_FROM_ALL)

add_executable(rendezvous-sdk-wire sdk-udp-probe.cpp)
target_compile_features(rendezvous-sdk-wire PRIVATE cxx_std_20)
target_link_libraries(rendezvous-sdk-wire PRIVATE aether)
add_library(socket-rx SHARED socket-rx.c)
target_link_libraries(socket-rx PRIVATE ${CMAKE_DL_LIBS})
set_target_properties(socket-rx PROPERTIES PREFIX "")

set(UDP_PROBE_UNITY_SOURCE "" CACHE PATH "Optional Unity checkout for focused SDK tests")
if(UDP_PROBE_UNITY_SOURCE)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(focused "${CMAKE_CURRENT_BINARY_DIR}/rendezvous_probe_tests.cpp")
  add_custom_command(OUTPUT "${focused}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/make-focused-tests.py"
            "${SDK_SOURCE}" "${focused}"
    DEPENDS make-focused-tests.py "${SDK_SOURCE}/tests/test-peer/main.cpp"
    VERBATIM)
  add_library(rendezvous_probe_unity STATIC "${UDP_PROBE_UNITY_SOURCE}/src/unity.c")
  target_include_directories(rendezvous_probe_unity PUBLIC "${UDP_PROBE_UNITY_SOURCE}/src")
  target_compile_definitions(rendezvous_probe_unity PUBLIC UNITY_INCLUDE_DOUBLE)
  add_executable(rendezvous-sdk-peer-test "${focused}")
  target_compile_features(rendezvous-sdk-peer-test PRIVATE cxx_std_20)
  target_link_libraries(rendezvous-sdk-peer-test PRIVATE aether rendezvous_probe_unity)
  enable_testing()
  add_test(NAME rendezvous_udp COMMAND rendezvous-sdk-peer-test)
endif()
