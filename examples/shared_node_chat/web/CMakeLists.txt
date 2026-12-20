function(configure_shared_chat_web target ui)
  target_link_libraries(${target} PRIVATE ${ui} apptraverse_ui_web)
  target_compile_options(${target} PRIVATE -pthread)
  target_link_options(${target} PRIVATE
    --bind
    -sWASM_BIGINT=1
    -pthread -sPTHREAD_POOL_SIZE=4 -sINITIAL_MEMORY=268435456 -sALLOW_MEMORY_GROWTH=0
    -sSTACK_SIZE=1048576 -sDEFAULT_PTHREAD_STACK_SIZE=2097152 -sEXIT_RUNTIME=0
    -lidbfs.js -sFORCE_FILESYSTEM=1 -sEXPORTED_RUNTIME_METHODS=FS,UTF8ToString,stringToNewUTF8
    -sEXPORTED_FUNCTIONS=_main,_malloc,_free
    "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/shell.html")
  set_target_properties(${target} PROPERTIES OUTPUT_NAME index SUFFIX .html)
  set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shell.html")
endfunction()

add_executable(shared_node_chat_web main.cpp)
configure_shared_chat_web(shared_node_chat_web apptraverse_shared_chat_ui)
configure_file(push-worker.js ${CMAKE_CURRENT_BINARY_DIR}/push-worker.js COPYONLY)

add_executable(apptraverse_shared_chat_web_fixture EXCLUDE_FROM_ALL main.cpp)
configure_shared_chat_web(apptraverse_shared_chat_web_fixture apptraverse_shared_chat_ui_fixture)
set_target_properties(apptraverse_shared_chat_web_fixture PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/test-artifacts/shared-chat-web")
target_compile_definitions(apptraverse_shared_chat_web_fixture PRIVATE
  APPTRAVERSE_CHAT_WEB_LOCAL_FIXTURE)
target_include_directories(apptraverse_shared_chat_web_fixture PRIVATE
  "${PROJECT_SOURCE_DIR}/tests")
