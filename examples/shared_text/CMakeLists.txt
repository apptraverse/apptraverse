add_executable(shared_text EXCLUDE_FROM_ALL main.cpp)
target_link_libraries(shared_text PRIVATE
  apptraverse_shared_chat_session apptraverse_shared_aether)
if(MINGW)
  target_link_options(shared_text PRIVATE -municode)
endif()

if(BUILD_TESTING)
  add_executable(apptraverse_shared_text_profile_lease_test profile_lease_test.cpp)
  target_compile_features(apptraverse_shared_text_profile_lease_test PRIVATE cxx_std_20)
  add_test(NAME apptraverse_shared_text_profile_lease_test
    COMMAND apptraverse_shared_text_profile_lease_test)
endif()
