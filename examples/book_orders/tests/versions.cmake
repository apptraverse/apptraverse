if(NOT EXISTS "${V1}" OR NOT EXISTS "${V2}")
  message(FATAL_ERROR "Both Book Orders release probes must be built")
endif()

string(RANDOM LENGTH 16 ALPHABET 0123456789abcdef suffix)
file(REAL_PATH "${CMAKE_CURRENT_BINARY_DIR}" profile_parent)
if(CMAKE_HOST_WIN32 AND IS_DIRECTORY "$ENV{TEMP}")
  file(REAL_PATH "$ENV{TEMP}" profile_parent)
endif()
set(profile "${profile_parent}/book-orders-versions-${suffix}")
if(EXISTS "${profile}")
  message(FATAL_ERROR "Release probe profile already exists: ${profile}")
endif()

function(run_release executable phase expected)
  execute_process(
    COMMAND "${executable}" "${profile}" "${phase}"
    TIMEOUT 25
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error)
  if(NOT result STREQUAL "${expected}")
    message(FATAL_ERROR "${phase} returned ${result}, expected ${expected}. Profile: ${profile}\n${output}${error}")
  endif()
  string(STRIP "${output}" output)
  message(STATUS "${output}")
endfunction()

run_release("${V1}" seed 86)
if(NOT EXISTS "${profile}/user.bin" OR NOT EXISTS "${profile}/local/user.bin")
  message(FATAL_ERROR "Interrupted V1 process did not leave native USER and LOCAL snapshots: ${profile}")
endif()
run_release("${V2}" upgrade 0)
run_release("${V1}" legacy-edit 0)
run_release("${V2}" verify 0)

# Clear only the test's generated directory inside its resolved parent.
file(REAL_PATH "${profile}" resolved_profile)
if(NOT resolved_profile STREQUAL profile)
  message(FATAL_ERROR "Unexpected release test profile location: ${resolved_profile}")
endif()
file(REMOVE_RECURSE "${resolved_profile}")
