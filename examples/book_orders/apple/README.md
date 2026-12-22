# Book Orders for Apple platforms

Use a Mac with Xcode 16 or later, CMake and Ninja. SwiftUI text selection requires macOS 15 or iOS 18. Both apps use the same SwiftUI code and Book Orders session.

## macOS

```sh
cmake -S . -B build/book-orders-macos -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DAPPTRAVERSE_BUILD_BOOK_ORDERS=ON \
  -DAPPTRAVERSE_AETHER_STREAM_HIERARCHY=OFF -DAPPTRAVERSE_BUILD_EXAMPLES=OFF \
  -DCMAKE_OSX_SYSROOT="$(xcrun --sdk macosx --show-sdk-path)" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_OSX_ARCHITECTURES="$(uname -m)"
cmake --build build/book-orders-macos --target book_orders
open build/book-orders-macos/examples/book_orders/apple/book_orders.app
```

Use `open -n` with `--args --profile /path/to/profile --name Name` to run a separate Æther identity and workspace profile. The optional `--offline` flag starts a profile with transport disabled. The optional `--version 1` selects the previous order model for compatibility scenarios.

## iOS simulator

```sh
cmake -S . -B build/book-orders-ios -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DAPPTRAVERSE_BUILD_BOOK_ORDERS=ON \
  -DAPPTRAVERSE_AETHER_STREAM_HIERARCHY=OFF -DAPPTRAVERSE_BUILD_EXAMPLES=OFF \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_OSX_SYSROOT="$(xcrun --sdk iphonesimulator --show-sdk-path)" \
  -DCMAKE_OSX_ARCHITECTURES="$(uname -m)"
cmake --build build/book-orders-ios --target book_orders
xcrun simctl install booted build/book-orders-ios/examples/book_orders/apple/book_orders.app
xcrun simctl launch booted org.apptraverse.BookOrders
```

The Apple apps show completion notifications in the workspace inbox. APNs delivery and managed updates require separate platform integration and provisioning.

The regional strings, Swift syntax and bundle property list were inspected on Windows. Building and exercising the Apple executables requires the Apple SDK and runtime. The Book Orders Apple targets have yet to run those checks.
