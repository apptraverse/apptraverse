function(apptraverse_add_shared_chat_apple_fixture platform)
  set(apple "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
  set(chat "${apple}/..")

  # Use the product model and session sources with a socket-free factory. This
  # target has no dependency on the SDK or the product's transport adapter.
  add_library(apptraverse_shared_chat_apple_fixture STATIC EXCLUDE_FROM_ALL
    "${chat}/chat_ui_model.cpp"
    "${chat}/chat_ui_session.cpp"
    "${chat}/chat_ui_supply.cpp"
    "${apple}/LocalFixtureTransport.cpp")
  target_link_libraries(apptraverse_shared_chat_apple_fixture PUBLIC
    apptraverse_shared_chat_session)
  target_include_directories(apptraverse_shared_chat_apple_fixture PUBLIC "${chat}")
  target_compile_definitions(apptraverse_shared_chat_apple_fixture PUBLIC
    "$<$<CONFIG:Debug>:APPTRAVERSE_CHAT_UI_PRODUCER>")

  set(bridge apptraverse_chat_${platform}_fixture_bridge)
  add_library(${bridge} STATIC EXCLUDE_FROM_ALL "${apple}/ChatBridge.mm")
  target_link_libraries(${bridge} PRIVATE apptraverse_shared_chat_apple_fixture
    apptraverse_ui_${platform}_bridge "-framework Foundation")
endfunction()
