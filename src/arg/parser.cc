// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#include "fpag/arg/parser.h"

#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fmt/core.h"
#include "fmt/format.h"
#include "fpag/arg/arg.h"
#include "fpag/arg/command.h"
#include "fpag/arg/error_code.h"
#include "fpag/arg/matches.h"
#include "fpag/arg/parse_error.h"
#include "fpag/arg/parse_result.h"
#include "fpag/arg/parse_status.h"
#include "fpag/base/numeric.h"

namespace arg {

namespace {

std::string_view get_from_argv(const void* ctx, usize index) {
  const char* const* argv = static_cast<const char* const*>(ctx);
  const char* str = argv[index];
  return str ? std::string_view(str) : std::string_view();
}

std::string_view get_from_span(const void* ctx, usize index) {
  auto* span = static_cast<const std::span<const std::string_view>*>(ctx);
  return (*span)[index];
}

}  // namespace

void Parser::add_error(ErrorCode code,
                       std::string&& context_arg,
                       std::string&& value_arg,
                       usize argument_index,
                       usize value_index) {
  errors_.emplace_back(code, std::move(context_arg), std::move(value_arg),
                       argument_index, value_index);
}

bool Parser::is_valid_choice(const Arg& arg, std::string_view value) const {
  if (arg.choices().empty()) {
    return true;
  }
  for (const auto& choice : arg.choices()) {
    if (choice == value) {
      return true;
    }
  }
  return false;
}

bool Parser::long_option(const std::vector<const Command*>& scope,
                         std::string_view raw_arg,
                         usize* i,
                         ParseContext& ctx,
                         ParseStatus* status) {
  const std::string_view content = raw_arg.substr(2);  // Strip "--"
  const usize option_index = *i;
  usize value_index = option_index;

  // Innermost level first: a level's own flags win over builtins, then
  // builtins (if enabled), then outer levels.
  for (const Command* const level : scope | std::views::reverse) {
    auto equal_pos = content.find('=');
    std::string_view key = content.substr(0, equal_pos);
    if (const Arg* arg = level->find_arg_by_long(key)) {
      std::string_view value;
      if (arg->is_optional_value()) {
        value = equal_pos != std::string_view::npos
                    ? content.substr(equal_pos + 1)
                    : arg->default_value();
      } else if (arg->is_flag()) {
        if (equal_pos != std::string_view::npos) {
          add_error(ErrorCode::FlagTakesNoValue, fmt::format("--{}", key), "",
                    option_index);
          return false;
        }
        value = "1";
      } else {
        if (equal_pos != std::string_view::npos) {
          value = content.substr(equal_pos + 1);
        } else {
          if (*i + 1 >= ctx.args.size || ctx.args[*i + 1].empty()) {
            add_error(ErrorCode::MissingValueForOption,
                      fmt::format("--{}", key), "", option_index);
            return false;
          }
          value = ctx.args[++*i];
          value_index = *i;
        }
      }

      if (!is_valid_choice(*arg, value)) {
        add_error(ErrorCode::InvalidChoice, std::string(arg->name()),
                  std::string(value), option_index, value_index);
        return false;
      }
      ctx.matches->add(arg->name(), value, option_index, value_index);
      return false;
    }

    if (level->builtin_enabled()) {
      if (content == BUILTIN_HELP_ARG_LONG) {
        *status = ParseStatus::HelpRequested;
        help_command_ = level;
        help_scope_ = scope;
        return true;
      } else if (content == BUILTIN_VERSION_ARG_LONG) {
        *status = ParseStatus::VersionRequested;
        return true;
      }
    }
  }

  auto equal_pos = content.find('=');
  const std::string_view key = content.substr(0, equal_pos);
  if (ctx.partial_mode) {
    if (ctx.unparsed) {
      ctx.unparsed->push_back(raw_arg);
    }
    return false;
  }
  add_error(ErrorCode::UnknownLongOption, std::string(key), "", option_index);
  return false;
}

bool Parser::short_options(const std::vector<const Command*>& scope,
                           std::string_view raw_arg,
                           usize* i,
                           ParseContext& ctx,
                           ParseStatus* status) {
  const std::string_view current = raw_arg.substr(1);  // Strip '-'
  const usize option_index = *i;
  usize value_index = option_index;

  for (usize c_idx = 0; c_idx < current.size(); ++c_idx) {
    const char c = current[c_idx];

    // Innermost level first: a level's own flags win over builtins, then
    // builtins (if enabled), then outer levels.
    const Arg* arg = nullptr;
    for (const Command* level : scope | std::views::reverse) {
      arg = level->find_arg_by_short(c);
      if (arg != nullptr) {
        break;
      }
      if (level->builtin_enabled()) {
        if (c == BUILTIN_HELP_ARG_SHORT) {
          *status = ParseStatus::HelpRequested;
          help_command_ = level;
          help_scope_ = scope;
          return true;
        } else if (c == BUILTIN_VERSION_ARG_SHORT) {
          *status = ParseStatus::VersionRequested;
          return true;
        }
      }
    }

    if (arg == nullptr) {
      if (ctx.partial_mode) {
        if (ctx.unparsed) {
          // Keep raw argument if unrecognized
          ctx.unparsed->push_back(raw_arg);
        }
        return false;
      }

      add_error(ErrorCode::UnknownShortOption, std::string(&c, 1), "",
                option_index);
      return false;
    }

    std::string_view value;
    if (arg->is_optional_value()) {
      // An attached value, `=value` or a plain remainder, or the
      // default; the next argument is never taken.
      if (c_idx + 1 < current.size()) {
        value = current.substr(c_idx + 1);
        if (!value.empty() && value.front() == '=') {
          value.remove_prefix(1);
        }
        c_idx = current.size();
      } else {
        value = arg->default_value();
      }
    } else if (arg->is_flag()) {
      value = "1";
    } else {
      if (c_idx + 1 < current.size()) {
        value = current.substr(c_idx + 1);
        c_idx = current.size();  // Consume rest as value
      } else {
        if (*i + 1 >= ctx.args.size || ctx.args[*i + 1].empty()) {
          add_error(ErrorCode::MissingValueForOption, fmt::format("-{}", c), "",
                    option_index);
          return false;
        }
        value = ctx.args[++*i];
        value_index = *i;
      }
    }

    if (!is_valid_choice(*arg, value)) {
      add_error(ErrorCode::InvalidChoice, std::string(arg->name()),
                std::string(value), option_index, value_index);
      return false;
    }
    ctx.matches->add(arg->name(), value, option_index, value_index);
  }
  return false;
}

ParseStatus Parser::parse(i32 argc, const char* const* argv, Matches* matches) {
  if (argc <= 0) {
    add_error(ErrorCode::InvalidArgCount, std::to_string(argc));
    return ParseStatus::Error;
  }
  const ArgSequence seq{
      .size = static_cast<usize>(argc),
      .at = get_from_argv,
      .ctx = argv,
  };
  ParseContext ctx{
      .args = seq,
      .matches = matches,
      .partial_mode = false,
  };
  return parse_impl(ctx);
}

ParseStatus Parser::parse(std::span<const std::string_view> args,
                          Matches* matches) {
  const ArgSequence seq{
      .size = args.size(),
      .at = get_from_span,
      .ctx = &args,
  };
  ParseContext ctx{
      .args = seq,
      .matches = matches,
      .partial_mode = false,
  };
  return parse_impl(ctx);
}

ParseStatus Parser::parse_partial(i32 argc,
                                  const char* const* argv,
                                  Matches* matches,
                                  std::vector<std::string_view>* unparsed) {
  if (argc <= 0) {
    add_error(ErrorCode::InvalidArgCount, std::to_string(argc));
    return ParseStatus::Error;
  }
  const ArgSequence seq{
      .size = static_cast<usize>(argc),
      .at = get_from_argv,
      .ctx = argv,
  };
  ParseContext ctx{
      .args = seq,
      .matches = matches,
      .unparsed = unparsed,
      .partial_mode = true,
  };
  return parse_impl(ctx);
}

ParseStatus Parser::parse_partial(std::span<const std::string_view> args,
                                  Matches* matches,
                                  std::vector<std::string_view>* unparsed) {
  const ArgSequence seq{
      .size = args.size(),
      .at = get_from_span,
      .ctx = &args,
  };
  ParseContext ctx{
      .args = seq,
      .matches = matches,
      .unparsed = unparsed,
      .partial_mode = true,
  };
  return parse_impl(ctx);
}

ParseResult<Matches> Parser::try_parse(i32 argc, const char* const* argv) & {
  Matches matches;
  const ParseStatus status = parse(argc, argv, &matches);

  switch (status) {
    case ParseStatus::Success:
      return ParseResult<Matches>::make_ok(std::move(matches));
    case ParseStatus::Error:
      return ParseResult<Matches>::make_err(std::vector<ParseError>(errors_));
    case ParseStatus::HelpRequested:
      return ParseResult<Matches>::make_help(help_message());
    case ParseStatus::VersionRequested:
      return ParseResult<Matches>::make_version(
          std::string(root_cmd_.version()));
    default:
      return ParseResult<Matches>::make_err(std::vector<ParseError>(errors_));
  }
}

ParseResult<Matches> Parser::try_parse(
    std::span<const std::string_view> args) & {
  Matches matches;
  const ParseStatus status = parse(args, &matches);

  switch (status) {
    case ParseStatus::Success:
      return ParseResult<Matches>::make_ok(std::move(matches));
    case ParseStatus::Error:
      return ParseResult<Matches>::make_err(std::vector<ParseError>(errors_));
    case ParseStatus::HelpRequested:
      return ParseResult<Matches>::make_help(help_message());
    case ParseStatus::VersionRequested:
      return ParseResult<Matches>::make_version(
          std::string(root_cmd_.version()));
    default:
      return ParseResult<Matches>::make_err(std::vector<ParseError>(errors_));
  }
}

ParseStatus Parser::parse_impl(ParseContext& ctx) {
  if (!ctx.matches) {
    add_error(ErrorCode::NullMatchesPointer);
    return ParseStatus::Error;
  }

  errors_.clear();
  help_command_ = nullptr;
  help_scope_.clear();
  bool stop_parsing_flags = false;

  // Command scope, outermost first. Descending into a subcommand appends to
  // it; flag lookup and required-argument validation follow the selection.
  std::vector<const Command*> scope;
  scope.push_back(&root_cmd_);

  for (usize i = 1; i < ctx.args.size; ++i) {
    const std::string_view current = ctx.args[i];
    if (current.empty()) {
      continue;
    }

    if (stop_parsing_flags) {
      if (ctx.partial_mode) {
        if (ctx.unparsed) {
          ctx.unparsed->push_back(current);
        }
      } else {
        ctx.matches->add_positional(current);
      }
      continue;
    }

    if (current == "--") {
      stop_parsing_flags = true;
      if (ctx.partial_mode && ctx.unparsed) {
        ctx.unparsed->push_back(current);
      }
      continue;
    }

    ParseStatus status = ParseStatus::Success;
    bool should_stop = false;

    if (current.starts_with("--")) {
      should_stop = long_option(scope, current, &i, ctx, &status);
    } else if (current.starts_with('-') && current.size() > 1) {
      should_stop = short_options(scope, current, &i, ctx, &status);
    } else if (const Command* sub = scope.back()->find_subcommand(current)) {
      scope.push_back(sub);
      ctx.matches->select_subcommand(sub->name());
      continue;
    } else {
      if (ctx.partial_mode) {
        if (ctx.unparsed) {
          ctx.unparsed->push_back(current);
        }
      } else {
        ctx.matches->add_positional(current);
      }
      continue;
    }

    if (should_stop) {
      return status;
    }
  }

  // Validate required arguments for every command on the selected path.
  for (const Command* const cmd : scope) {
    for (const auto& arg : cmd->args()) {
      if (arg.is_required() && !ctx.matches->has(arg.name())) {
        std::string arg_name =
            !arg.long_name().empty()
                ? fmt::format("--{}", arg.long_name())
                : fmt::format("-{}", arg.short_name().value_or('?'));

        add_error(ErrorCode::MissingRequiredArgument, std::move(arg_name));
      }
    }
  }

  return errors_.empty() ? ParseStatus::Success : ParseStatus::Error;
}

}  // namespace arg
