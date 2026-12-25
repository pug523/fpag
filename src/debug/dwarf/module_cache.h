// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "fpag/base/numeric.h"
#include "fpag/build/build_config.h"

#if FPAG_BUILD_FLAG(IS_OS_LINUX) || FPAG_BUILD_FLAG(IS_OS_ANDROID)

#include "debug/dwarf/module.h"

namespace debug::dwarf {

// Remembers the objects symbolication has already read.
//
// Opening an object is not cheap: it maps the file, reads its section table,
// sorts its symbol table and walks its debug information. Symbolication asks
// about the same handful of objects over and over, so the cache is shared by
// every pass in the process: after the first trace, a lookup is an offset and
// a binary search. Entries are only ever added, so a Module handed out stays
// valid for the life of the process, and the reads behind that pointer touch
// nothing the mutex guards.
class ModuleCache {
 public:
  ModuleCache() = default;
  ~ModuleCache() = default;

  ModuleCache(const ModuleCache&) = delete;
  ModuleCache& operator=(const ModuleCache&) = delete;

  // The view of the object at `path`, read the first time it is asked for and
  // remembered after that. The answer is never null; a file that is not an
  // object this reader reads gives a module that is not loaded. Safe to call
  // from several threads at once.
  [[nodiscard]] const Module* at(const char* path);

 private:
  struct Entry {
    std::string path;
    std::unique_ptr<Module> module;
  };

  // Guards entries_ and the construction of the Modules inside it. A Module
  // is immutable once at() has published it, so the reads a lookup makes
  // through the returned pointer need no lock of their own.
  std::mutex mutex_;
  std::vector<Entry> entries_;
};

// The process-wide cache. Built the first time symbolication needs it and
// never destroyed: a crash during static destruction still names its frames,
// and a destroyed cache would fault inside the handler that asks.
[[nodiscard]] ModuleCache& shared_module_cache();

}  // namespace debug::dwarf

#endif  // FPAG_BUILD_FLAG(IS_OS_LINUX) || FPAG_BUILD_FLAG(IS_OS_ANDROID)
