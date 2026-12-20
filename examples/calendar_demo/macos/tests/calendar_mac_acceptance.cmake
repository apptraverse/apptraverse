if(NOT DEFINED CALENDAR_MAC_FIXTURE OR NOT DEFINED CALENDAR_MAC_TEST_ROOT)
  message(FATAL_ERROR "Specify the Calendar fixture and test artifact directory")
endif()

string(TIMESTAMP timestamp "%Y%m%d-%H%M%S")
string(RANDOM LENGTH 8 ALPHABET 0123456789abcdef suffix)
set(run_root "${CALENDAR_MAC_TEST_ROOT}/${timestamp}-${suffix}")
set(offline_marker "${run_root}/offline.marker")
file(MAKE_DIRECTORY "${run_root}/profile")

function(run_phase phase)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env
      "APPTRAVERSE_MAC_CALENDAR_TEST_ROOT=${run_root}"
      "APPTRAVERSE_MAC_CALENDAR_TEST_PHASE=${phase}"
      "APPTRAVERSE_CALENDAR_FIXTURE_OFFLINE_FILE=${offline_marker}"
      ${reorder_environment}
      "${CALENDAR_MAC_FIXTURE}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 240)
  file(WRITE "${run_root}/${phase}.log" "${output}${errors}")
  if(NOT "${result}" STREQUAL "0")
    message(FATAL_ERROR "macOS Calendar ${phase} failed (${result})\n${output}${errors}\nArtifacts at ${run_root}")
  endif()
  message(STATUS "${output}")
endfunction()

if(CALENDAR_MAC_TEST_PHASE STREQUAL "reorder")
  string(TIMESTAMP reorder_timestamp "%s" UTC)
  set(reorder_environment "APPTRAVERSE_CALENDAR_FIXTURE_REORDER_TIMESTAMP=${reorder_timestamp}")
  run_phase(reorder-seed)
  file(WRITE "${offline_marker}" "")
  run_phase(reorder)
else()
  run_phase(seed)
  file(WRITE "${offline_marker}" "")
  run_phase(recover)
endif()
message(STATUS "macOS Calendar native acceptance artifacts at ${run_root}")
