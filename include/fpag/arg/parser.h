// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#pragma once

#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fpag/arg/arg.h"
#include "fpag/arg/command.h"
#include "fpag/arg/error_code.h"
#include "fpag/arg/error_formatter.h"
#include "fpag/arg/help_formatter.h"
#include "fpag/arg/matches.h"
#include "fpag/arg/parse_error.h"
#include "fpag/arg/parse_result.h"
#include "fpag/arg/parse_status.h"
#include "fpag/arg/version_formatter.h"
#include "fpag/base/numeric.h"
#include "fpag/term/color_style.h"
#include "fpag/term/console.h"

namespace arg {

/// Stateful execution engine for parsing command-line input against a Command
/// schema.
class Parser {
 public:
  explicit Parser(Command&& root_command)
      : root_cmd_(std::move(root_command)) {}
  ~Parser() = default;

  Parser(const Parser&) = delete;
  Parser& operator=(const Parser&) = delete;

  Parser(Parser&&) noexcept = default;
  Parser& operator=(Parser&&) noexcept = default;

  /// Full zero-allocation parsers
  ParseStatus parse(i32 argc, const char* const* argv, Matches* matches);
  ParseStatus parse(std::span<const std::string_view> args, Matches* matches);

  /// Partial zero-allocation parsers
  /// Stores unrecognized options and positional arguments into @p unparsed.
  ParseStatus parse_partial(i32 argc,
                            const char* const* argv,
                            Matches* matches,
                            std::vector<std::string_view>* unparsed);
  ParseStatus parse_partial(std::span<const std::string_view> args,
                            Matches* matches,
                            std::vector<std::string_view>* unparsed);

  /// The result borrows the command tree (argument and subcommand names), so
  /// the parser has to outlive it. There is deliberately no rvalue overload:
  /// a temporary parser would take the tree the result points into with it.
  ParseResult<Matches> try_parse(i32 argc, const char* const* argv) &;
  ParseResult<Matches> try_parse(std::span<const std::string_view> args) &;

  /// Fixed-size array overloads
  template <usize N>
  inline ParseStatus parse(const std::string_view (&args)[N],
                           Matches* matches) {
    return parse(std::span<const std::string_view>(args, N), matches);
  }

  template <usize N>
  inline ParseStatus parse_partial(const std::string_view (&args)[N],
                                   Matches* matches,
                                   std::vector<std::string_view>* unparsed) {
    return parse_partial(std::span<const std::string_view>(args, N), matches,
                         unparsed);
  }

  inline const Command& root_command() const { return root_cmd_; }

  inline const std::vector<ParseError>& errors() const& { return errors_; }
  inline std::vector<ParseError>&& errors() && { return std::move(errors_); }

  template <ErrorFormatter F = DefaultErrorFormatter>
  inline std::string error_message(
      F&& f = {},
      term::ColorStyle color_style =
          term::console_color_style(term::Stream::Stdout)) {
    return std::move(f)(root_cmd_.name(), errors_, color_style);
  }

  template <HelpFormatter F = DefaultHelpFormatter>
  inline std::string help_message(
      F&& f = {},
      term::ColorStyle color_style =
          term::console_color_style(term::Stream::Stdout)) const {
    // After a parse, help renders for the command level where --help/-h
    // matched (a subcommand when selected); otherwise the root command.
    const Command& command =
        help_command_ != nullptr ? *help_command_ : root_cmd_;
    std::vector<const Command*> ancestors;
    for (const Command* const level : help_scope_) {
      if (level != &command) {
        ancestors.push_back(level);
      }
    }
    return std::move(f)(HelpContext{command, ancestors}, color_style);
  }

  template <VersionFormatter F = DefaultVersionFormatter>
  inline std::string version_message(
      F&& f = {},
      term::ColorStyle color_style =
          term::console_color_style(term::Stream::Stdout)) const {
    return std::move(f)(root_cmd_.name(), root_cmd_.version(), color_style);
  }

  static constexpr const char* BUILTIN_HELP_ARG_LONG = "help";
  static constexpr const char BUILTIN_HELP_ARG_SHORT = 'h';
  static constexpr const char* BUILTIN_VERSION_ARG_LONG = "version";
  static constexpr const char BUILTIN_VERSION_ARG_SHORT = 'v';

 private:
  struct ArgSequence {
    usize size;
    std::string_view (*at)(const void* ctx, usize index);
    const void* ctx;

    inline std::string_view operator[](usize index) const {
      return at(ctx, index);
    }
  };

  // Internal state container for unified parsing logic
  struct ParseContext {
    const ArgSequence& args;
    Matches* matches;
    std::vector<std::string_view>* unparsed = nullptr;
    bool partial_mode = false;
  };

  ParseStatus parse_impl(ParseContext& ctx);

  void add_error(ErrorCode code,
                 std::string&& context_arg = "",
                 std::string&& value_arg = "",
                 usize argument_index = NO_ARGUMENT_INDEX,
                 usize value_index = NO_ARGUMENT_INDEX);

  // Flag lookup walks the scope innermost-first: a subcommand's own flags
  // win, then outer levels (so root-level globals work after a subcommand).
  // Builtin --help/-h and --version/-v are handled at the innermost level
  // with builtins enabled; help renders for that level.
  bool long_option(const std::vector<const Command*>& scope,
                   std::string_view raw_arg,
                   usize* i,
                   ParseContext& ctx,
                   ParseStatus* status);

  bool short_options(const std::vector<const Command*>& scope,
                     std::string_view raw_arg,
                     usize* i,
                     ParseContext& ctx,
                     ParseStatus* status);

  bool is_valid_choice(const Arg& arg, std::string_view value) const;

  Command root_cmd_;
  std::vector<ParseError> errors_;
  // Command level where --help/-h last matched (for help_message()).
  // Reset on every parse_impl run; null means the root command.
  const Command* help_command_ = nullptr;
  // The scope at that moment, outermost first. A subcommand's help has
  // to render the flags of the commands it was reached through.
  std::vector<const Command*> help_scope_ = {};
};

}  // namespace arg
