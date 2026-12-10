CPMAddPackage(NAME update_lab_7zip GITHUB_REPOSITORY ip7z/7zip
  GIT_TAG d3296e39e1f1f92c7b41c0c3848e65640428d42d DOWNLOAD_ONLY YES)
set(lzma_sources "${update_lab_7zip_SOURCE_DIR}/C")
add_library(apptraverse_lzma1 STATIC
  "${lzma_sources}/LzmaEnc.c" "${lzma_sources}/LzFind.c"
  "${lzma_sources}/CpuArch.c" "${lzma_sources}/LzmaDec.c")
target_compile_definitions(apptraverse_lzma1 PRIVATE Z7_ST)
target_include_directories(apptraverse_lzma1 PUBLIC "${lzma_sources}")

# External codec hot loops retain symbols in Debug, without changing the model
# build, assertions, LZMA properties or the single-threaded format. MSVC Debug
# /RTC1 is incompatible with /O2; leave that toolchain's policy unchanged.
if(NOT MSVC AND CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
  target_compile_options(apptraverse_lzma1 PRIVATE "$<$<CONFIG:Debug>:-O2>")
endif()

CPMAddPackage(NAME apptraverse_lz4 GITHUB_REPOSITORY lz4/lz4
  GIT_TAG ebb370ca83af193212df4dcbadcc5d87bc0de2f0 DOWNLOAD_ONLY YES)
add_library(apptraverse_storage_codecs STATIC
  "${apptraverse_lz4_SOURCE_DIR}/lib/lz4.c")
target_include_directories(apptraverse_storage_codecs PUBLIC
  "${apptraverse_lz4_SOURCE_DIR}/lib")
target_link_libraries(apptraverse_storage_codecs PUBLIC apptraverse_lzma1)
