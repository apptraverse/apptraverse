#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>

#include "profile_lease.h"

int main() {
  namespace fs = std::filesystem;
  auto const nonce = std::chrono::steady_clock::now().time_since_epoch().count();
  auto const profile = fs::temp_directory_path() /
      ("apptraverse-shared-text-lease-" + std::to_string(nonce));
  if (!fs::create_directory(profile)) return 1;
  auto const lock_path = profile / "session.lock";
  bool exclusive = false;
  std::error_code error;
  {
    shared_text::ProfileLease holder{lock_path, error};
    if (error) {
      std::cerr << error.message() << '\n';
      return 1;
    }
    shared_text::ProfileLease contender{lock_path, error};
    exclusive = static_cast<bool>(error);
  }
  bool reopened = false;
  {
    shared_text::ProfileLease returning{lock_path, error};
    reopened = !error;
  }
  fs::remove(lock_path);
  fs::remove(profile);
  if (!exclusive || !reopened) {
    std::cerr << "Profile lease did not exclude a competitor or allow restart\n";
    return 1;
  }
}
