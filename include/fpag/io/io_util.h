// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#pragma once

#include <cerrno>
#include <cstddef>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "fpag/base/numeric.h"

namespace io {

bool is_file(const std::string& file_name);
bool is_dir(const std::string& dir_name);

// The process's current working directory in the host's spelling, or
// empty when it cannot be read.
std::string current_working_directory();

i32 open(const std::string& path, i32 flags, i32 mode);
i32 open(const std::string& path, i32 flags);
i32 open(const std::string& path);
void close(i32 fd);

bool create_file(const std::string& path, bool exist_ok = true);
bool create_directory(const std::string& path, bool exist_ok = true);

bool remove_file(const std::string& path);
bool remove_directory(const std::string& path);

// The entries of `dir_name` as (name, is_directory) pairs, without the
// "." and ".." entries a listing yields. False when the directory
// cannot be opened; `entries` is then empty.
bool list_directory(const std::string& dir_name,
                    std::vector<std::pair<std::string, bool>>& entries);

bool rename_file(const std::string& old_path, const std::string& new_path);

isize file_size(const std::string& path);
std::string read_file(const std::string& path);

// Reads the file's bytes, saying when the read did not happen: false
// names a path that is no readable regular file - absent, denied, or no
// file at all - or a read that came up short of the size the file
// itself reported. True hands back exactly the bytes on disk, empty for
// an empty file.
bool try_read_file(const std::string& path, std::string& out);

bool write_file(const std::span<const u8> data, const std::string& output_path);

// File descriptors are 0, 1 and 2 on every platform fpag supports, so this
// does not need a platform branch and the header does not need a platform
// include.
constexpr i32 STDIN_FD = 0;
constexpr i32 STDOUT_FD = 1;
constexpr i32 STDERR_FD = 2;

void write(i32 fd, const char* data, usize size);

// Reads up to `size` bytes, returning the count read, 0 at end of file, or
// a negative value on error. A short read is not an error: a pipe and a
// terminal both deliver less than asked for.
isize read(i32 fd, char* data, usize size);

}  // namespace io
