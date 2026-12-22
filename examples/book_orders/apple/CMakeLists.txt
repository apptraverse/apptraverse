# SwiftUI text selection requires macOS 15 or iOS 18.
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  set(BOOK_ORDERS_APPLE_SYSTEM iOS)
  set(BOOK_ORDERS_APPLE_MINIMUM 18.0)
  set(BOOK_ORDERS_APPLE_FRAMEWORK UIKit)
  set(BOOK_ORDERS_APPLE_SWIFT_PLATFORM "${_apptraverse_ios_swift_platform}")
  set(BOOK_ORDERS_APPLE_BUNDLE_PLATFORM "${_apptraverse_ios_bundle_platform}")
else()
  set(BOOK_ORDERS_APPLE_SYSTEM macOS)
  set(BOOK_ORDERS_APPLE_MINIMUM 15.0)
  set(BOOK_ORDERS_APPLE_FRAMEWORK AppKit)
  set(BOOK_ORDERS_APPLE_SWIFT_PLATFORM macosx)
  set(BOOK_ORDERS_APPLE_BUNDLE_PLATFORM MacOSX)
endif()
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET OR CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS BOOK_ORDERS_APPLE_MINIMUM)
  message(FATAL_ERROR "Book Orders requires ${BOOK_ORDERS_APPLE_SYSTEM} ${BOOK_ORDERS_APPLE_MINIMUM} or newer. Set CMAKE_OSX_DEPLOYMENT_TARGET.")
endif()

add_library(book_orders_apple_swift STATIC BookOrdersApp.swift BookOrdersPresenter.swift)
set_target_properties(book_orders_apple_swift PROPERTIES Swift_MODULE_NAME BookOrders)
target_compile_options(book_orders_apple_swift PRIVATE
  "SHELL:-import-objc-header \"${CMAKE_CURRENT_SOURCE_DIR}/BookOrdersBridge.h\"")

add_executable(book_orders MACOSX_BUNDLE BookOrdersBridge.mm)
target_compile_options(book_orders PRIVATE -fobjc-arc -fno-objc-exceptions)
target_link_libraries(book_orders PRIVATE book_orders_apple_swift book_orders_session
  "-framework Foundation" "-framework SwiftUI" "-framework ${BOOK_ORDERS_APPLE_FRAMEWORK}")
get_filename_component(_book_orders_swift_bin "${CMAKE_Swift_COMPILER}" DIRECTORY)
target_link_options(book_orders PRIVATE
  "-L${CMAKE_OSX_SYSROOT}/usr/lib/swift"
  "-L${_book_orders_swift_bin}/../lib/swift/${BOOK_ORDERS_APPLE_SWIFT_PLATFORM}"
  "-Wl,-rpath,/usr/lib/swift")
set_target_properties(book_orders PROPERTIES
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
  MACOSX_BUNDLE_BUNDLE_NAME "Book Orders"
  MACOSX_BUNDLE_GUI_IDENTIFIER "org.apptraverse.BookOrders"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "0.2"
  MACOSX_BUNDLE_BUNDLE_VERSION "2")
