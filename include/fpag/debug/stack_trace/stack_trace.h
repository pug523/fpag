// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "fpag/base/numeric.h"
#include "fpag/build/build_config.h"
#include "fpag/debug/stack_trace/stack_frame.h"

namespace debug {

enum class StackTraceStatus : u8 {
  Uninitialized,
  Initialized,
  Collected,
  Failed,
};

class StackTrace {
 public:
  StackTrace() = default;
  ~StackTrace() = default;

  StackTrace(const StackTrace&) = delete;
  StackTrace& operator=(const StackTrace&) = delete;

#if FPAG_BUILD_FLAG(IS_OS_ANDROID)
  // Android has an issue with deep stack traces, so we limit it to 62.
  static constexpr usize MAX_TRACE_DEPTH = 62;
#else
  // Seems reasonable for most cases without being huge.
  static constexpr usize MAX_TRACE_DEPTH = 256;
#endif

  // Initializes the stack trace with a buffer of `frames_buf` which has `depth`
  // frames. `depth` must be less than or equal to MAX_TRACE_DEPTH.
  void init(StackTraceFrame* frames_buf,
            usize depth = MAX_TRACE_DEPTH,
            usize skip = 2);

  // Collects the current stack trace up to the `depth_`.
  // Must be called before `print_trace()` or `to_string()`.
  void collect_trace();

  // Prints the stack trace to the console with a prefix.
  void print_trace(std::string_view prefix = "") const;

  // Returns a string representation of the stack trace.
  std::string to_string() const;

  // Returns the number of frames actually captured (0 before collect_trace).
  usize frame_count() const { return count_; }

  // Returns the captured frames (valid after collect_trace).
  const StackTraceFrame* frames() const { return frames_; }

 private:
  // Copies `str` into string_buffer_ and returns a string_view into it.
  // The view remains valid as long as string_buffer_ is not modified.
  std::string_view intern_string(std::string_view str);

  StackTraceFrame* frames_ = nullptr;
  // Maximum number of frames to capture (set by init()).
  usize depth_ = MAX_TRACE_DEPTH;

  // Number of frames to skip before capturing (set by init()).
  usize skip_ = 0;

  // Number of frames actually captured by collect_trace().
  usize count_ = 0;

  // Stable storage for symbolicated strings (function names, file paths).
  // string_view members inside StackTraceFrame point into this buffer.
  std::vector<char> string_buffer_;
  StackTraceStatus status_ = StackTraceStatus::Uninitialized;
};

// Simple helper that prints the current stack trace to the console.
void print_stack_trace_from_here();

// Writes the current stack as raw addresses, one per line, and resolves
// nothing. Everything it does is allowed in a signal handler: the frames and
// the text live in its own frame, the capture reads unwind tables that are
// already mapped, and the output is a write. Naming a frame needs the loader,
// the heap and a demangler, none of which a handler that interrupted them can
// have, so what this leaves behind is the addresses, which are what a debugger
// or addr2line takes. It also works when the thread stack is exhausted, which
// is when a crash is most worth reporting.
void print_raw_stack_from_here() noexcept;

}  // namespace debug
