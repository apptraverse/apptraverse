#pragma once

#include <filesystem>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace shared_text {

// The OS releases the lease when the process exits. Keep the lock file at a
// stable path so racing processes always contend for the same file.
class ProfileLease {
 public:
  explicit ProfileLease(std::filesystem::path const& path, std::error_code& error) {
    error.clear();
#ifdef _WIN32
    handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                          OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle_ == INVALID_HANDLE_VALUE) {
      error.assign(GetLastError(), std::system_category());
      return;
    }
    OVERLAPPED offset{};
    if (!LockFileEx(handle_, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY,
                    0, 1, 0, &offset)) {
      error.assign(GetLastError(), std::system_category());
      CloseHandle(handle_);
      handle_ = INVALID_HANDLE_VALUE;
    }
#else
    fd_ = open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    if (fd_ < 0) {
      error.assign(errno, std::generic_category());
      return;
    }
    if (flock(fd_, LOCK_EX | LOCK_NB) != 0) {
      error.assign(errno, std::generic_category());
      close(fd_);
      fd_ = -1;
    }
#endif
  }

  ~ProfileLease() {
#ifdef _WIN32
    if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
#else
    if (fd_ >= 0) close(fd_);
#endif
  }

  ProfileLease(ProfileLease const&) = delete;
  ProfileLease& operator=(ProfileLease const&) = delete;

 private:
#ifdef _WIN32
  HANDLE handle_{INVALID_HANDLE_VALUE};
#else
  int fd_{-1};
#endif
};

}  // namespace shared_text
