// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#include "fpag/arg/help_formatter.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "fmt/base.h"
#include "fmt/core.h"
#include "fpag/arg/arg.h"
#include "fpag/arg/command.h"
#include "fpag/base/numeric.h"
#include "fpag/term/color_style.h"
#include "fpag/term/style.h"

namespace arg {

namespace {

// Formats option flags/arguments cleanly into a buffer
// (e.g., "  -c, --config <file>")
std::string format_option_spec(const Arg& arg) {
  std::string opt_spec;
  opt_spec.reserve(64);

  opt_spec += "  ";
  if (arg.short_name()) {
    opt_spec += '-';
    opt_spec += *arg.short_name();
    if (!arg.long_name().empty()) {
      opt_spec += ", ";
    }
  } else {
    opt_spec += "    ";
  }

  if (!arg.long_name().empty()) {
    opt_spec += "--";
    opt_spec += arg.long_name();
  }

  const bool plain_flag = arg.is_flag() && !arg.is_optional_value();
  if (!plain_flag) {
    std::string choices;
    if (!arg.value_name().empty()) {
      choices = std::string(arg.value_name());
    } else if (!arg.choices().empty()) {
      for (usize i = 0; i < arg.choices().size(); ++i) {
        if (i > 0) {
          choices += '|';
        }
        choices += arg.choices()[i];
      }
    } else {
      choices = "value";
    }
    if (arg.is_optional_value()) {
      opt_spec += "[=";
      opt_spec += choices;
      opt_spec += ']';
    } else {
      opt_spec += " <";
      opt_spec += choices;
      opt_spec += '>';
    }
  }

  return opt_spec;
}

void render_option_line(std::back_insert_iterator<std::string> out,
                        std::string_view opt_spec,
                        usize max_opt_width,
                        std::string_view help_text,
                        std::string_view default_value,
                        bool is_required,
                        term::ColorStyle color_style) {
  const char* italic = term::style_code(term::ITALIC, color_style);
  const char* reset = term::style_code(term::RESET, color_style);
  const char* bright_cyan = term::style_code(term::FG_BRIGHT_CYAN, color_style);
  const char* gray = term::style_code(term::FG_GRAY, color_style);

  // Option specification with padding
  const usize visible_len = opt_spec.size();
  fmt::format_to(out, "{}{}{}", bright_cyan, opt_spec, reset);

  if (visible_len < max_opt_width) {
    fmt::format_to(out, "{:>{}}", "", max_opt_width - visible_len);
  }
  fmt::format_to(out, "  ");

  // Description
  fmt::format_to(out, "{}", help_text);
  if (!default_value.empty()) {
    fmt::format_to(out, " (default: {})", default_value);
  }
  if (is_required) {
    fmt::format_to(out, " {}{}[required]{}", gray, italic, reset);
  }
  fmt::format_to(out, "\n");
}

}  // namespace

std::string DefaultHelpFormatter::operator()(
    const HelpContext& context,
    term::ColorStyle color_style) const {
  const Command& command = context.command;
  std::string result;

  constexpr usize MARGIN = 512;
  constexpr usize ESTIMATED_STR_LEN_PER_ARGS = 128;
  const usize estimated_size =
      MARGIN + (command.args().size() * ESTIMATED_STR_LEN_PER_ARGS);
  result.reserve(estimated_size);

  auto out = std::back_inserter(result);

  constexpr usize TERMINAL_WIDTH = 60;

  const char* bold = term::style_code(term::BOLD, color_style);
  const char* underline = term::style_code(term::UNDERLINE, color_style);
  const char* reset = term::style_code(term::RESET, color_style);
  const char* blue = term::style_code(term::FG_BLUE, color_style);
  const char* bright_magenta =
      term::style_code(term::FG_BRIGHT_MAGENTA, color_style);

  // Title section
  if (!command.name().empty()) {
    usize pad = (command.name().size() < TERMINAL_WIDTH)
                    ? (TERMINAL_WIDTH - command.name().size()) / 2
                    : 0;
    fmt::format_to(out, "{:>{}}{}{}{}{}\n\n", "", pad, bold, underline,
                   command.name(), reset);
  }

  // About section
  if (!command.about().empty()) {
    std::string_view full_about = command.about();
    usize pad = (full_about.size() < TERMINAL_WIDTH)
                    ? (TERMINAL_WIDTH - full_about.size()) / 2
                    : 0;
    fmt::format_to(out, "{:>{}}{}{}{}\n\n", "", pad, blue, full_about, reset);
  }

  // Usage section
  constexpr usize MIN_DESCRIPTION_MARGIN = 20;
  if (!command.subcommands().empty()) {
    fmt::format_to(out, "{}{}Usage{}: {}{}{} {}{}[Options]{} {}{}[Command]{}\n",
                   bold, underline, reset, bold, command.name(), reset,
                   bright_magenta, bold, reset, bright_magenta, bold, reset);
    fmt::format_to(out, "\n{}{}Commands{}:\n", bold, underline, reset);

    usize max_command_width = MIN_DESCRIPTION_MARGIN;
    for (const Command& sub : command.subcommands()) {
      max_command_width = std::max(max_command_width, sub.name().length());
    }

    for (const Command& sub : command.subcommands()) {
      fmt::format_to(out, "  {:<{}}  {}\n", sub.name(), max_command_width,
                     sub.about());
    }
  } else {
    fmt::format_to(out, "{}{}Usage{}: {}{}{} {}{}[Options]{}\n", bold,
                   underline, reset, bold, command.name(), reset,
                   bright_magenta, bold, reset);
  }

  fmt::format_to(out, "\n{}{}Options{}:\n", bold, underline, reset);

  // A command inherits the flags of every command it was reached
  // through. Their help belongs here too, in a section of its own so a
  // reader can tell them from the flags this command declares.
  std::vector<std::string_view> seen;
  std::vector<const Arg*> inherited;
  for (const Command* const ancestor : context.ancestors) {
    for (const Arg& arg : ancestor->args()) {
      if (std::find(seen.begin(), seen.end(), arg.name()) == seen.end()) {
        seen.push_back(arg.name());
        inherited.push_back(&arg);
      }
    }
  }

  // Calculate option alignment column width over both sections, so the
  // descriptions line up whichever section a flag appears in.
  usize max_opt_width = MIN_DESCRIPTION_MARGIN;
  std::vector<std::string> opt_specs;
  opt_specs.reserve(command.args().size());
  for (const Arg& arg : command.args()) {
    opt_specs.push_back(format_option_spec(arg));
    max_opt_width = std::max(max_opt_width, opt_specs.back().size());
  }
  std::vector<std::string> inherited_specs;
  inherited_specs.reserve(inherited.size());
  for (const Arg* const arg : inherited) {
    inherited_specs.push_back(format_option_spec(*arg));
    max_opt_width = std::max(max_opt_width, inherited_specs.back().size());
  }

  // Render user options
  for (usize i = 0; i < command.args().size(); ++i) {
    const Arg& arg = command.args()[i];
    render_option_line(out, opt_specs[i], max_opt_width, arg.help(),
                       arg.default_value(), arg.is_required(), color_style);
  }

  if (!inherited.empty()) {
    fmt::format_to(out, "\n{}{}Global options{}:\n", bold, underline, reset);
    for (usize i = 0; i < inherited.size(); ++i) {
      const Arg& arg = *inherited[i];
      render_option_line(out, inherited_specs[i], max_opt_width, arg.help(),
                         arg.default_value(), arg.is_required(), color_style);
    }
  }

  // Render built-in options
  if (command.builtin_enabled()) {
    render_option_line(out, "  -h, --help", max_opt_width, "Print help message",
                       "", false, color_style);
    if (!command.version().empty()) {
      render_option_line(out, "  -v, --version", max_opt_width,
                         "Print version information", "", false, color_style);
    }
  }

  return result;
}

}  // namespace arg
