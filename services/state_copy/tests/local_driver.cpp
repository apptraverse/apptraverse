// SPDX-License-Identifier: Apache-2.0
#include "../store.h"

#include <iostream>

using apptraverse::state_copy::Store;

// Test-only process. Its caller supplies a synthetic actor instead of Æther.
int main(int argc, char* argv[]) {
  if (argc != 4) return 2;
  std::string error;
  auto store = Store::Open(argv[2], error);
  if (!store) {
    std::cerr << error << '\n';
    return 1;
  }
  if (std::string_view{argv[1]} == "enroll") {
    if (store->Enroll(argv[3], error)) return 0;
    std::cerr << error << '\n';
    return 1;
  }
  const std::string_view mode = argv[1];
  if (mode != "request" && mode != "session") return 2;
  std::string frame;
  while (std::getline(std::cin, frame)) {
    std::cout << store->Handle(argv[3], frame) << std::endl;
    if (mode == "request") return 0;
  }
}
