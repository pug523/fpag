// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#pragma once

#include <concepts>
#include <span>
#include <string>

#include "fpag/arg/command.h"
#include "fpag/term/color_style.h"

namespace arg {

// The command help was asked for, and the commands it was reached
// through, outermost first. A subcommand accepts its ancestors' flags,
// so help for one has to render both its own options and theirs.
struct HelpContext {
  const Command& command;
  std::span<const Command* const> ancestors;
};

template <typename F>
concept HelpFormatter = requires(const F& f,
                                 const HelpContext& context,
                                 term::ColorStyle color_style) {
  { f(context, color_style) } -> std::same_as<std::string>;
};

struct DefaultHelpFormatter {
  std::string operator()(const HelpContext& context,
                         term::ColorStyle color_style) const;
};

}  // namespace arg
