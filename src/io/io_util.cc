// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#include "fpag/io/io_util.h"

#include <cerrno>
#include <cstdio>
#include <span>
#include <string>
#include <utility>

#include "fpag/base/limits.h"
#include "fpag/base/numeric.h"
#include "fpag/build/build_flag.h"

#if FPAG_BUILD_FLAG(IS_OS_WIN)
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <windows.h>

#include <vector>
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#error "Unsupported platform"
#endif

#include <fcntl.h>
#include <sys/stat.h>

namespace io {

namespace {

class ScopedFd {
 public:
  explicit ScopedFd(i32 fd = -1) : fd_(fd) {}
  ~ScopedFd() { reset(); }

  ScopedFd(const ScopedFd&) = delete;
  ScopedFd& operator=(const ScopedFd&) = delete;

  ScopedFd(ScopedFd&& other) noexcept : fd_(other.fd_) { other.fd_ = -1; }

  ScopedFd& operator=(ScopedFd&& other) noexcept {
    if (this != &other) {
      reset();
      fd_ = other.fd_;
      other.fd_ = -1;
    }
    return *this;
  }

  void reset(i32 new_fd = -1) {
    if (fd_ != -1) {
      close(fd_);
    }
    fd_ = new_fd;
  }

  [[nodiscard]] i32 get() const { return fd_; }
  [[nodiscard]] bool is_valid() const { return fd_ != -1; }

 private:
  i32 fd_ = -1;
};

}  // namespace

void write(i32 fd, const char* data, usize size) {
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  ::_write(fd, data, static_cast<u32>(size));
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  [[maybe_unused]] const isize written = ::write(fd, data, size);
#endif
}

isize read(i32 fd, char* data, usize size) {
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  return static_cast<isize>(::_read(fd, data, static_cast<u32>(size)));
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  // ssize_t, so isize rather than a narrower type: a pipe hands back
  // whatever is ready, and a caller looping on a short read has to be able
  // to see the difference between 0 and a partial one.
  return static_cast<isize>(::read(fd, data, size));
#endif
}

bool is_file(const std::string& file_name) {
  const char* ptr = file_name.c_str();
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  DWORD attributes = GetFileAttributesA(ptr);
  return (attributes != INVALID_FILE_ATTRIBUTES &&
          !(attributes & FILE_ATTRIBUTE_DIRECTORY));
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  struct stat buffer;
  return (::stat(ptr, &buffer) == 0) && S_ISREG(buffer.st_mode);
#endif
}

bool is_dir(const std::string& dir_name) {
  const char* ptr = dir_name.c_str();
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  DWORD attributes = GetFileAttributesA(ptr);
  return (attributes != INVALID_FILE_ATTRIBUTES &&
          (attributes & FILE_ATTRIBUTE_DIRECTORY));
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  struct stat buffer;
  return (::stat(ptr, &buffer) == 0) && S_ISDIR(buffer.st_mode);
#endif
}

std::string current_working_directory() {
  std::vector<char> buffer(4096);
  while (true) {
#if FPAG_BUILD_FLAG(IS_OS_WIN)
    char* result = ::_getcwd(buffer.data(), static_cast<i32>(buffer.size()));
#else
    char* result = ::getcwd(buffer.data(), buffer.size());
#endif
    if (result != nullptr) {
      return buffer.data();
    }
    if (errno != ERANGE) {
      return "";
    }
    buffer.resize(buffer.size() * 2);
  }
}

bool list_directory(const std::string& dir_name,
                    std::vector<std::pair<std::string, bool>>& entries) {
  entries.clear();
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  const std::string pattern = dir_name + "\\*";
  WIN32_FIND_DATAA data{};
  const HANDLE handle = ::FindFirstFileA(pattern.c_str(), &data);
  if (handle == INVALID_HANDLE_VALUE) {
    return false;
  }
  do {
    const std::string name(data.cFileName);
    if (name == "." || name == "..") {
      continue;
    }
    entries.emplace_back(
        name, (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0);
  } while (::FindNextFileA(handle, &data) != 0);
  ::FindClose(handle);
  return true;
#else
  DIR* const handle = ::opendir(dir_name.c_str());
  if (handle == nullptr) {
    return false;
  }
  while (const dirent* const entry = ::readdir(handle)) {
    const std::string name(entry->d_name);
    if (name == "." || name == "..") {
      continue;
    }
    bool is_directory = entry->d_type == DT_DIR;
    if (entry->d_type == DT_UNKNOWN) {
      struct stat info{};
      std::string full = dir_name;
      full += '/';
      full += name;
      is_directory = ::stat(full.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
    }
    entries.emplace_back(name, is_directory);
  }
  ::closedir(handle);
  return true;
#endif
}

i32 open(const std::string& path, i32 flags, i32 mode) {
  const char* ptr = path.c_str();
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  return ::_open(ptr, flags, mode);
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  return ::open(ptr, flags, mode);
#endif
}

i32 open(const std::string& path, i32 flags) {
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  constexpr i32 DEFAULT_MODE = _S_IREAD | _S_IWRITE;
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  constexpr i32 DEFAULT_MODE = 0644;
#endif
  return open(path, flags, DEFAULT_MODE);
}

i32 open(const std::string& path) {
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  constexpr i32 DEFAULT_FLAGS = _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY;
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  constexpr i32 DEFAULT_FLAGS = O_WRONLY | O_CREAT | O_TRUNC;
#endif
  return open(path, DEFAULT_FLAGS);
}

void close(i32 fd) {
  if (fd < 0) {
    return;
  }
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  ::_close(fd);
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  ::close(fd);
#endif
}

bool create_file(const std::string& path, bool exist_ok) {
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  i32 flags = _O_WRONLY | _O_CREAT | _O_BINARY;
  if (!exist_ok) {
    flags |= _O_EXCL;
  } else {
    flags |= _O_TRUNC;
  }
  ScopedFd fd(open(path, flags, _S_IREAD | _S_IWRITE));
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  i32 flags = O_WRONLY | O_CREAT;
  if (!exist_ok) {
    flags |= O_EXCL;
  } else {
    flags |= O_TRUNC;
  }
  const ScopedFd fd(open(path, flags, 0644));
#endif

  return fd.is_valid();
}

bool create_directory(const std::string& path, bool exist_ok) {
  const char* ptr = path.c_str();
  i32 res = -1;

#if FPAG_BUILD_FLAG(IS_OS_WIN)
  res = ::_mkdir(ptr);
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  res = ::mkdir(ptr, 0755);
#endif

  if (res == 0) {
    return true;
  }

  if (exist_ok && errno == EEXIST) {
    return is_dir(path);
  }

  return false;
}

bool remove_file(const std::string& path) {
  const char* ptr = path.c_str();
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  return DeleteFileA(ptr) != 0;
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  return ::unlink(ptr) == 0;
#endif
}

bool remove_directory(const std::string& path) {
  const char* ptr = path.c_str();
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  return RemoveDirectoryA(ptr) != 0;
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  return ::rmdir(ptr) == 0;
#endif
}

bool rename_file(const std::string& old_path, const std::string& new_path) {
  const char* old_ptr = old_path.c_str();
  const char* new_ptr = new_path.c_str();
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  return MoveFileA(old_ptr, new_ptr) != 0;
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  return ::rename(old_ptr, new_ptr) == 0;
#endif
}

isize file_size(const std::string& path) {
  if (!is_file(path)) {
    return -1;
  }
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  const ScopedFd fd(open(path, _O_RDONLY | _O_BINARY));
  if (!fd.is_valid()) {
    return -1;
  }
  struct _stat64i32 st;
  if (_fstat(fd.get(), &st) != 0) {
    return -1;
  }
#else
  const ScopedFd fd(open(path, O_RDONLY));
  if (!fd.is_valid()) {
    return -1;
  }
  struct stat st;
  if (fstat(fd.get(), &st) != 0) {
    return -1;
  }
#endif
  // A 32-bit isize cannot name a file at or above 2 GiB, and a negative size
  // is not a file: report both the same way as an unreadable file instead of
  // returning a wrapped size.
  const i64 size = static_cast<i64>(st.st_size);
  if (size < 0 || size > ISIZE_MAX) {
    return -1;
  }
  return static_cast<isize>(size);
}

bool try_read_file(const std::string& path, std::string& out) {
  const isize size = file_size(path);
  if (size < 0) {
    return false;
  }
#if FPAG_BUILD_FLAG(IS_OS_WIN)
  const ScopedFd fd(open(path, _O_RDONLY | _O_BINARY));
#else
  const ScopedFd fd(open(path, O_RDONLY));
#endif
  if (!fd.is_valid()) {
    return false;
  }

  std::string result;
  result.resize(static_cast<usize>(size));
  isize total_read = 0;
  while (total_read < size) {
#if FPAG_BUILD_FLAG(IS_OS_WIN)
    // Both branches have to produce the same type, or the accumulation below
    // is a conversion rather than an addition.
    const isize bytes = static_cast<isize>(
        _read(fd.get(), &result[static_cast<usize>(total_read)],
              static_cast<u32>(size - total_read)));
#else
    const isize bytes =
        ::read(fd.get(), &result[static_cast<usize>(total_read)],
               static_cast<usize>(size - total_read));
#endif
    if (bytes <= 0) {
      break;
    }
    total_read += bytes;
  }
  // The size came from this file moments ago, so a read that falls short
  // of it failed part way rather than meeting a smaller file: report the
  // failure instead of handing back bytes a caller would take for the
  // whole file.
  if (total_read != size) {
    return false;
  }
  out = std::move(result);
  return true;
}

std::string read_file(const std::string& path) {
  std::string out;
  (void)try_read_file(path, out);
  return out;
}

bool write_file(const std::span<const u8> data,
                const std::string& output_path) {
  if (data.empty()) {
    return false;
  }

#if FPAG_BUILD_FLAG(IS_OS_WIN)
  // The POSIX-portability layer's _open maps O_CREAT | O_TRUNC to a
  // create disposition some builds of the MSVC crt resolve through a
  // handle the wineserver rejects on a previously-used name, while
  // CreateFileW itself is consistent on both host and cross-compile
  // setups. Going through the Win32 API removes both that gap and the
  // truncate-by-presumed-position step below.
  const int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                       output_path.c_str(), -1, nullptr, 0);
  if (wlen == 0) {
    return false;
  }
  std::vector<wchar_t> wpath(static_cast<size_t>(wlen), L'\0');  // NOLINT
  if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, output_path.c_str(),
                          -1, wpath.data(), wlen) == 0) {
    return false;
  }
  HANDLE h = CreateFileW(wpath.data(), GENERIC_WRITE,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) {
    return false;
  }
  const u8* ptr = data.data();
  usize remaining = data.size();
  bool ok = true;
  while (remaining > 0) {
    const DWORD want =
        remaining > 0x8000u ? 0x8000u : static_cast<DWORD>(remaining);
    DWORD written = 0;
    if (!WriteFile(h, ptr, want, &written, nullptr) || written == 0) {
      ok = false;
      break;
    }
    ptr += written;
    remaining -= static_cast<usize>(written);
  }
  CloseHandle(h);
  return ok;
#elif FPAG_BUILD_FLAG(IS_OS_POSIX)
  constexpr i32 FLAGS = O_WRONLY | O_CREAT | O_TRUNC;
  constexpr i32 MODE = 0644;
  const ScopedFd fd(open(output_path, FLAGS, MODE));
  if (!fd.is_valid()) {
    return false;
  }

  const u8* ptr_ = data.data();
  usize remaining_ = data.size();
  while (remaining_ > 0) {
    const isize bytes = ::write(fd.get(), ptr_, remaining_);
    if (bytes <= 0) {
      return false;
    }
    ptr_ += bytes;
    remaining_ -= static_cast<usize>(bytes);
  }
  return true;
#endif
  return false;
}

}  // namespace io
