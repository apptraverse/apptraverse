#include "../windows/session.h"

// Only the test executable uses a scratch directory.
int main() {
  auto scratch = std::filesystem::current_path() / "counter-smoke";
  return guest_counter::RunWindow({scratch / "user", scratch / "local"});
}
