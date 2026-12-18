// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#pragma once

#include <string>
#include <utility>

#include "fpag/arg/error_code.h"
#include "fpag/base/numeric.h"

namespace arg {

// Zero-based index into the original argv, including argv[0]. No token is
// available for errors such as a missing required argument.
inline constexpr usize NO_ARGUMENT_INDEX = static_cast<usize>(-1);

struct ParseError {
  ErrorCode code{ErrorCode::None};
  /// Flag/option name (e.g., "--foo" or "-f")
  std::string context;
  /// Optional context value (e.g., invalid choice supplied)
  std::string value;
  usize argument_index = NO_ARGUMENT_INDEX;
  usize value_index = NO_ARGUMENT_INDEX;

  ParseError(ErrorCode c,
             std::string ctx,
             std::string val = "",
             usize arg_index = NO_ARGUMENT_INDEX,
             usize val_index = NO_ARGUMENT_INDEX)
      : code(c),
        context(std::move(ctx)),
        value(std::move(val)),
        argument_index(arg_index),
        value_index(val_index) {}
};

}  // namespace arg
