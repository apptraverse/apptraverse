add_executable(shared_text EXCLUDE_FROM_ALL main.cpp)
target_link_libraries(shared_text PRIVATE
  apptraverse_shared_chat_session apptraverse_shared_aether)
if(MINGW)
  target_link_options(shared_text PRIVATE -municode)
endif()
