// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#include "fpag/arg/parser.h"

#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "catch2/catch_test_macros.hpp"
#include "fpag/arg/arg.h"
#include "fpag/arg/command.h"
#include "fpag/arg/error_code.h"
#include "fpag/arg/matches.h"
#include "fpag/arg/parse_error.h"
#include "fpag/arg/parse_status.h"
// #include "fpag/debug/dlog.h"

namespace arg {

TEST_CASE("Parser returns NullMatchesPointer on null matches input",
          "[arg][parser]") {
  Parser parser(CommandBuilder("app", "1.0.0").build());

  SECTION("Null matches with span overload") {
    const std::string_view args[] = {"app"};
    const ParseStatus status = parser.parse(args, nullptr);
    CHECK(status == ParseStatus::Error);
    REQUIRE(parser.errors().size() == 1);
    CHECK(parser.errors()[0].code == ErrorCode::NullMatchesPointer);
  }

  SECTION("Null matches with argc/argv overload") {
    // NOLINTNEXTLINE(misc-const-correctness)
    const char* argv[] = {"app"};
    const ParseStatus status = parser.parse(1, argv, nullptr);
    CHECK(status == ParseStatus::Error);
    REQUIRE(parser.errors().size() == 1);
    CHECK(parser.errors()[0].code == ErrorCode::NullMatchesPointer);
  }

  SECTION("Null matches with parse_partial overload") {
    std::vector<std::string_view> unparsed;
    const std::string_view args[] = {"app"};
    const ParseStatus status = parser.parse_partial(args, nullptr, &unparsed);
    CHECK(status == ParseStatus::Error);
    REQUIRE(parser.errors().size() == 1);
    CHECK(parser.errors()[0].code == ErrorCode::NullMatchesPointer);
  }
}

TEST_CASE("Parser handles raw C-style argc/argv interface", "[arg][parser]") {
  Parser parser(CommandBuilder("app", "1.0.0")
                    .add_arg(ArgBuilder("port").short_name('p').build())
                    .build());

  SECTION("Valid argc and argv pointers") {
    Matches matches;
    // NOLINTNEXTLINE(misc-const-correctness)
    const char* argv[] = {"app", "-p", "8080"};
    const ParseStatus status = parser.parse(3, argv, &matches);

    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("port").unwrap() == "8080");
  }

  SECTION("Fails on invalid argc <= 0") {
    Matches matches;
    // NOLINTNEXTLINE(misc-const-correctness)
    const char* argv[] = {"app"};

    const ParseStatus status_zero = parser.parse(0, argv, &matches);
    CHECK(status_zero == ParseStatus::Error);
    REQUIRE_FALSE(parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::InvalidArgCount);

    const ParseStatus status_neg = parser.parse(-1, argv, &matches);
    CHECK(status_neg == ParseStatus::Error);
    REQUIRE_FALSE(parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::InvalidArgCount);
  }

  SECTION("parse_partial with invalid argc <= 0") {
    Matches matches;
    std::vector<std::string_view> unparsed;
    // NOLINTNEXTLINE(misc-const-correctness)
    const char* argv[] = {"app"};

    const ParseStatus status =
        parser.parse_partial(0, argv, &matches, &unparsed);
    CHECK(status == ParseStatus::Error);
    CHECK(parser.errors()[0].code == ErrorCode::InvalidArgCount);
  }
}

TEST_CASE("Parser supports std::span, vector, and array literals",
          "[arg][parser]") {
  Parser parser(
      CommandBuilder("app", "1.0.0")
          .add_arg(
              ArgBuilder("config").long_name("config").short_name('c').build())
          .build());

  SECTION("Explicit std::span<const std::string_view>") {
    Matches matches;
    const std::string_view raw_args[] = {"app", "--config", "sys.json"};
    const std::span<const std::string_view> span_args(raw_args);

    const ParseStatus status = parser.parse(span_args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("config").unwrap() == "sys.json");
  }

  SECTION("Implicit conversion from std::vector<std::string_view>") {
    Matches matches;
    const std::vector<std::string_view> vec_args = {"app", "-c", "vec.json"};

    const ParseStatus status = parser.parse(vec_args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("config").unwrap() == "vec.json");
  }

  SECTION("Fixed-size array overload for parse and parse_partial") {
    Matches matches;
    const std::string_view arr_args[] = {"app", "-c", "arr.json"};

    ParseStatus status = parser.parse(arr_args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("config").unwrap() == "arr.json");

    Matches partial_matches;
    std::vector<std::string_view> unparsed;
    status = parser.parse_partial(arr_args, &partial_matches, &unparsed);
    REQUIRE(status == ParseStatus::Success);
    CHECK(partial_matches.get<std::string_view>("config").unwrap() ==
          "arr.json");
  }
}

TEST_CASE("Parser parses long options and short options", "[arg][parser]") {
  Parser parser(CommandBuilder("app", "1.0.0")
                    .add_arg(ArgBuilder("port")
                                 .short_name('p')
                                 .long_name("port")
                                 .help("Port number")
                                 .build())
                    .add_arg(ArgBuilder("host")
                                 .short_name('h')
                                 .long_name("host")
                                 .help("Host address")
                                 .build())
                    .build());

  SECTION("Separate arguments for short options") {
    Matches matches;
    const std::string_view args[] = {"app", "-p", "8080", "-h", "localhost"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("port").unwrap() == "8080");
    CHECK(matches.get<std::string_view>("host").unwrap() == "localhost");
  }

  SECTION("Inline short options (-p8080)") {
    Matches matches;
    const std::string_view args[] = {"app", "-p8080"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("port").unwrap() == "8080");
  }

  SECTION("Long options with '=' syntax") {
    Matches matches;
    const std::string_view args[] = {"app", "--port=9000", "--host=127.0.0.1"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("port").unwrap() == "9000");
    CHECK(matches.get<std::string_view>("host").unwrap() == "127.0.0.1");
  }

  SECTION("Ignores empty elements in arguments") {
    Matches matches;
    const std::string_view args[] = {"app", "", "--port", "8080", ""};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("port").unwrap() == "8080");
  }
}

TEST_CASE("Parser handles optional-value flags", "[arg][parser]") {
  Parser parser(CommandBuilder("app", "1.0.0")
                    .add_arg(ArgBuilder("color")
                                 .long_name("color")
                                 .optional_value()
                                 .default_value("auto")
                                 .choices({"auto", "always", "never"})
                                 .build())
                    .add_arg(ArgBuilder("level")
                                 .short_name('l')
                                 .optional_value()
                                 .default_value("brief")
                                 .choices({"brief", "full"})
                                 .build())
                    .build());

  SECTION("A bare flag records the default") {
    Matches matches;
    const std::string_view args[] = {"app", "--color"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("color").unwrap() == "auto");
  }

  SECTION("An attached value is taken") {
    Matches matches;
    const std::string_view args[] = {"app", "--color=always"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("color").unwrap() == "always");
  }

  SECTION("An unknown attached value is rejected") {
    Matches matches;
    const std::string_view args[] = {"app", "--color=sometimes"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::Error);
    REQUIRE_FALSE(parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::InvalidChoice);
  }

  SECTION("The following argument is never taken as the value") {
    Matches matches;
    const std::string_view args[] = {"app", "--color", "pos"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("color").unwrap() == "auto");
    REQUIRE(matches.positionals().size() == 1);
    CHECK(matches.positionals()[0] == "pos");
  }

  SECTION("A short flag takes the rest of its token as the value") {
    Matches matches;
    const std::string_view args[] = {"app", "-lfull"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("level").unwrap() == "full");
  }

  SECTION("A short flag takes '=value' as the value") {
    Matches matches;
    const std::string_view args[] = {"app", "-l=full"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("level").unwrap() == "full");
  }

  SECTION("A bare short flag records the default") {
    Matches matches;
    const std::string_view args[] = {"app", "-l"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("level").unwrap() == "brief");
  }
}

TEST_CASE("Parser handles boolean flags and flag bundling", "[arg][parser]") {
  Parser parser(
      CommandBuilder("app", "1.0.0")
          .add_arg(ArgBuilder("verbose")
                       .short_name('v')
                       .long_name("verbose")
                       .is_flag()
                       .build())
          .add_arg(ArgBuilder("all").short_name('a').is_flag().build())
          .add_arg(ArgBuilder("force").short_name('f').is_flag().build())
          .build());

  SECTION("Bundled short flags (-vaf)") {
    Matches matches;
    const std::string_view args[] = {"app", "-vaf"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.has("verbose"));
    CHECK(matches.has("all"));
    CHECK(matches.has("force"));
  }

  SECTION("Error if a flag is given a value using '='") {
    Matches matches;
    const std::string_view args[] = {"app", "--verbose=true"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::Error);
    REQUIRE_FALSE(parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::FlagTakesNoValue);
  }
}

TEST_CASE("Parser parse_partial feature", "[arg][parser]") {
  Parser parser(
      CommandBuilder("app", "1.0.0")
          .add_arg(
              ArgBuilder("output").short_name('o').long_name("output").build())
          .add_arg(ArgBuilder("verbose").short_name('v').is_flag().build())
          .build());

  SECTION("Collects unknown long/short flags and positionals into unparsed") {
    Matches matches;
    std::vector<std::string_view> unparsed;
    const std::string_view args[] = {"app", "--unknown-long", "-o", "out.txt",
                                     "-z",  "pos1",           "-v"};

    const ParseStatus status = parser.parse_partial(args, &matches, &unparsed);

    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("output").unwrap() == "out.txt");
    CHECK(matches.has("verbose"));

    REQUIRE(unparsed.size() == 3);
    CHECK(unparsed[0] == "--unknown-long");
    CHECK(unparsed[1] == "-z");
    CHECK(unparsed[2] == "pos1");
  }

  SECTION("Passes unparsed vector as nullptr safely") {
    Matches matches;
    const std::string_view args[] = {"app", "--unknown", "-o", "out.txt"};

    const ParseStatus status = parser.parse_partial(args, &matches, nullptr);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("output").unwrap() == "out.txt");
  }

  SECTION("Preserves double-dash and remaining args in partial mode") {
    Matches matches;
    std::vector<std::string_view> unparsed;
    const std::string_view args[] = {"app", "-v", "--", "rest1", "rest2"};

    const ParseStatus status = parser.parse_partial(args, &matches, &unparsed);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.has("verbose"));

    REQUIRE(unparsed.size() == 3);
    CHECK(unparsed[0] == "--");
    CHECK(unparsed[1] == "rest1");
    CHECK(unparsed[2] == "rest2");
  }
}

TEST_CASE("Parser positionals accumulation and double dash", "[arg][parser]") {
  Parser parser(CommandBuilder("app", "1.0.0")
                    .add_arg(ArgBuilder("output").short_name('o').build())
                    .build());

  SECTION("Interleaved positionals and flags") {
    Matches matches;
    const std::string_view args[] = {"app", "input1.txt", "-o", "out.txt",
                                     "input2.txt"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("output").unwrap() == "out.txt");

    const auto& pos = matches.positionals();
    REQUIRE(pos.size() == 2);
    CHECK(pos[0] == "input1.txt");
    CHECK(pos[1] == "input2.txt");
  }

  SECTION("Double dash (--) forces remaining args as positionals") {
    Matches matches;
    const std::string_view args[] = {"app", "--", "-o", "not_an_option.txt"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK_FALSE(matches.has("output"));

    const auto& pos = matches.positionals();
    REQUIRE(pos.size() == 2);
    CHECK(pos[0] == "-o");
    CHECK(pos[1] == "not_an_option.txt");
  }
}

TEST_CASE("Parser handles choices restriction", "[arg][parser]") {
  Parser parser(CommandBuilder("app", "1.0.0")
                    .add_arg(ArgBuilder("mode")
                                 .long_name("mode")
                                 .short_name('m')
                                 .choices({"fast", "slow", "balanced"})
                                 .build())
                    .build());

  SECTION("Valid choice passes") {
    Matches matches;
    const std::string_view args[] = {"app", "--mode", "fast"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("mode").unwrap() == "fast");
  }

  SECTION("Invalid choice fails") {
    Matches matches;
    const std::string_view args[] = {"app", "--mode", "ultra"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::Error);
    REQUIRE_FALSE(parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::InvalidChoice);
    CHECK(parser.errors()[0].argument_index == 1);
    CHECK(parser.errors()[0].value_index == 2);
  }

  SECTION("Invalid inline choice points at one token") {
    Matches matches;
    const std::string_view args[] = {"app", "--mode=ultra"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::Error);
    REQUIRE_FALSE(parser.errors().empty());
    CHECK(parser.errors()[0].argument_index == 1);
    CHECK(parser.errors()[0].value_index == 1);
  }
}

TEST_CASE("Parser required arguments verification", "[arg][parser]") {
  Parser parser(CommandBuilder("app", "1.0.0")
                    .add_arg(ArgBuilder("config")
                                 .long_name("config")
                                 .short_name('c')
                                 .required(true)
                                 .build())
                    .build());

  SECTION("Fails when required arg is absent") {
    Matches matches;
    const std::string_view args[] = {"app"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::Error);
    REQUIRE_FALSE(parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::MissingRequiredArgument);
    CHECK(parser.errors()[0].argument_index == NO_ARGUMENT_INDEX);
    CHECK(parser.errors()[0].value_index == NO_ARGUMENT_INDEX);
  }

  SECTION("Succeeds when required arg is present") {
    Matches matches;
    const std::string_view args[] = {"app", "-c", "settings.json"};

    const ParseStatus status = parser.parse(args, &matches);
    REQUIRE(status == ParseStatus::Success);
    CHECK(matches.get<std::string_view>("config").unwrap() == "settings.json");
  }
}

TEST_CASE("Parser builtin help and version triggers", "[arg][parser]") {
  Parser parser(CommandBuilder("app", "1.0.0").about("My App").build());

  SECTION("Trigger builtin help (--help) and help_message") {
    Matches matches;
    const std::string_view args[] = {"app", "--help"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::HelpRequested);
    CHECK_FALSE(parser.help_message().empty());
    // FPAG_DLOG("sample help message:\n{}", parser.help_message());
  }

  SECTION("Trigger builtin help (-h)") {
    Matches matches;
    const std::string_view args[] = {"app", "-h"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::HelpRequested);
  }

  SECTION("Trigger builtin version (--version)") {
    Matches matches;
    const std::string_view args[] = {"app", "--version"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::VersionRequested);
    CHECK(parser.root_command().version() == "1.0.0");
    // FPAG_DLOG("sample version message:\n{}", parser.version_message());
  }

  SECTION("Trigger builtin version (-v)") {
    Matches matches;
    const std::string_view args[] = {"app", "-v"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::VersionRequested);
  }

  SECTION("Trigger builtin help (--help) and rvalue help_message") {
    Matches matches;
    const std::string_view args[] = {"app", "--help"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::HelpRequested);
    CHECK_FALSE(std::move(parser).help_message().empty());
  }

  SECTION("Disabled builtins treat --help as unknown option") {
    Parser custom_parser(
        CommandBuilder("app", "1.0.0").builtin_enabled(false).build());
    Matches matches;
    const std::string_view args[] = {"app", "--help"};

    const ParseStatus status = custom_parser.parse(args, &matches);
    CHECK(status == ParseStatus::Error);
    REQUIRE_FALSE(custom_parser.errors().empty());
    CHECK(custom_parser.errors()[0].code == ErrorCode::UnknownLongOption);

    // Test rvalue and lvalue error_message
    CHECK_FALSE(custom_parser.error_message().empty());
    CHECK_FALSE(std::move(custom_parser).error_message().empty());
  }
}

TEST_CASE("Subcommand help names the flags it inherits", "[arg][parser]") {
  Parser parser(
      CommandBuilder("app", "1.0.0")
          .add_arg(ArgBuilder("verbose").is_flag(true).help("Be noisy").build())
          .add_subcommand(
              CommandBuilder("build")
                  .add_arg(
                      ArgBuilder("fast").is_flag(true).help("Go fast").build())
                  .build())
          .build());
  Matches matches;
  const std::string_view args[] = {"app", "build", "--help"};

  REQUIRE(parser.parse(args, &matches) == ParseStatus::HelpRequested);
  const std::string text = parser.help_message();
  CHECK(text.find("Global options") != std::string::npos);
  CHECK(text.find("--verbose") != std::string::npos);
  CHECK(text.find("Be noisy") != std::string::npos);
  CHECK(text.find("--fast") != std::string::npos);
  CHECK(text.find("Go fast") != std::string::npos);
}

TEST_CASE("Parser reports errors for unknown and missing options",
          "[arg][parser]") {
  Parser parser(CommandBuilder("app", "1.0.0")
                    .add_arg(ArgBuilder("file").short_name('f').build())
                    .build());

  SECTION("Unknown long option") {
    Matches matches;
    const std::string_view args[] = {"app", "--unknown"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::Error);
    REQUIRE_FALSE(parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::UnknownLongOption);
  }

  SECTION("Unknown short option") {
    Matches matches;
    const std::string_view args[] = {"app", "-z"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::Error);
    REQUIRE_FALSE(parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::UnknownShortOption);
  }

  SECTION("Missing value at end of args (long option)") {
    Parser p2(CommandBuilder("app", "1.0.0")
                  .add_arg(ArgBuilder("file").long_name("file").build())
                  .build());
    Matches matches;
    const std::string_view args[] = {"app", "--file"};

    const ParseStatus status = p2.parse(args, &matches);
    CHECK(status == ParseStatus::Error);
    REQUIRE_FALSE(p2.errors().empty());
    CHECK(p2.errors()[0].code == ErrorCode::MissingValueForOption);
    CHECK(p2.errors()[0].argument_index == 1);
    CHECK(p2.errors()[0].value_index == NO_ARGUMENT_INDEX);
  }

  SECTION("Missing value at end of args (short option)") {
    Matches matches;
    const std::string_view args[] = {"app", "-f"};

    const ParseStatus status = parser.parse(args, &matches);
    CHECK(status == ParseStatus::Error);
    REQUIRE_FALSE(parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::MissingValueForOption);
  }
}

TEST_CASE("Parser try_parse interface", "[arg][parser]") {
  SECTION("Success case returning parsed Matches") {
    Parser parser(
        CommandBuilder("app", "1.0.0")
            .add_arg(
                ArgBuilder("port").short_name('p').long_name("port").build())
            .build());

    const std::string_view span_args[] = {"app", "--port", "8080"};
    // NOLINTNEXTLINE(misc-const-correctness)
    const char* argv[] = {"app", "-p", "9090"};

    auto res_span = parser.try_parse(span_args);
    REQUIRE(res_span.is_ok());
    CHECK(std::move(res_span).unwrap().get<std::string_view>("port").unwrap() ==
          "8080");

    auto res_argv = parser.try_parse(3, argv);
    REQUIRE(res_argv.is_ok());
    CHECK(std::move(res_argv).unwrap().get<std::string_view>("port").unwrap() ==
          "9090");
  }

  SECTION("Error status returning vector of ParseError") {
    Parser parser(CommandBuilder("app", "1.0.0")
                      .add_arg(ArgBuilder("port").short_name('p').build())
                      .build());

    const std::string_view args[] = {"app", "-p"};

    auto res_lvalue = parser.try_parse(args);
    REQUIRE(res_lvalue.is_err());
    const auto& errors_lvalue = std::move(res_lvalue).unwrap_err();
    REQUIRE_FALSE(errors_lvalue.empty());
    CHECK(errors_lvalue[0].code == ErrorCode::MissingValueForOption);
  }

  SECTION("HelpRequested status returning help text") {
    Parser parser(CommandBuilder("app", "1.0.0").about("Test App").build());

    const std::string_view args[] = {"app", "--help"};

    auto res_lvalue = parser.try_parse(args);
    REQUIRE(res_lvalue.is_help());
    CHECK_FALSE(std::move(res_lvalue).unwrap_help().empty());
  }

  SECTION("VersionRequested status returning version string") {
    Parser parser(CommandBuilder("app", "2.5.0").build());

    const std::string_view args[] = {"app", "--version"};

    auto res_lvalue = parser.try_parse(args);
    REQUIRE(res_lvalue.is_version());
    CHECK(std::move(res_lvalue).unwrap_version() == "2.5.0");
  }
}

namespace {

// Detects whether try_parse is callable on an rvalue parser.
template <typename T, typename = void>
struct HasRvalueTryParse : std::false_type {};

template <typename T>
struct HasRvalueTryParse<
    T,
    std::void_t<decltype(std::declval<T>().try_parse(
        std::declval<std::span<const std::string_view>>()))>> : std::true_type {
};

}  // namespace

TEST_CASE("Parser try_parse requires a parser that outlives the result",
          "[arg][parser]") {
  // The parsed Matches refers to argument names and to the command path, all
  // of which live in the command tree. A temporary parser would take the tree
  // down before the result is read, so only lvalue calls are accepted.
  static_assert(!HasRvalueTryParse<Parser>::value);
  static_assert(HasRvalueTryParse<Parser&>::value);

  Parser parser(CommandBuilder("app", "1.0.0")
                    .add_subcommand(CommandBuilder("run").build())
                    .build());
  const std::string_view args[] = {"app", "run"};

  auto result = parser.try_parse(args);
  REQUIRE(result.is_ok());
  CHECK(std::move(result).unwrap().selected_command() == "run");
}

TEST_CASE("Parser subcommand dispatch", "[arg][parser]") {
  auto make_parser = [] {
    return Parser(CommandBuilder("app", "1.0.0")
                      .add_arg(ArgBuilder("verbose")
                                   .long_name("verbose")
                                   .short_name('V')
                                   .is_flag(true)
                                   .build())
                      .add_subcommand(CommandBuilder("build")
                                          .about("Build the project")
                                          .add_arg(ArgBuilder("release")
                                                       .long_name("release")
                                                       .is_flag(true)
                                                       .build())
                                          .build())
                      .add_subcommand(CommandBuilder("run")
                                          .about("Run the project")
                                          .add_arg(ArgBuilder("target")
                                                       .long_name("target")
                                                       .required()
                                                       .build())
                                          .build())
                      .build());
  };

  SECTION("Descent records the selected subcommand") {
    Parser parser = make_parser();
    Matches matches;
    const std::string_view args[] = {"app", "build", "--release"};
    REQUIRE(parser.parse(args, &matches) == ParseStatus::Success);
    REQUIRE(matches.command_path().size() == 1);
    CHECK(matches.command_path()[0] == "build");
    CHECK(matches.selected_command() == "build");
    CHECK(matches.has("release"));
  }

  SECTION("Root flags work before and after the subcommand") {
    {
      Parser parser = make_parser();
      Matches matches;
      const std::string_view args[] = {"app", "--verbose", "build"};
      REQUIRE(parser.parse(args, &matches) == ParseStatus::Success);
      CHECK(matches.selected_command() == "build");
      CHECK(matches.has("verbose"));
    }
    {
      Parser parser = make_parser();
      Matches matches;
      const std::string_view args[] = {"app", "build", "--verbose"};
      REQUIRE(parser.parse(args, &matches) == ParseStatus::Success);
      CHECK(matches.selected_command() == "build");
      CHECK(matches.has("verbose"));
    }
  }

  SECTION("Subcommand flags are unknown at root level") {
    Parser parser = make_parser();
    Matches matches;
    const std::string_view args[] = {"app", "--release"};
    CHECK(parser.parse(args, &matches) == ParseStatus::Error);
    REQUIRE(!parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::UnknownLongOption);
    CHECK(matches.command_path().empty());
  }

  SECTION("Positionals after a subcommand stay positional") {
    Parser parser = make_parser();
    Matches matches;
    const std::string_view args[] = {"app", "build", "foo.txt"};
    REQUIRE(parser.parse(args, &matches) == ParseStatus::Success);
    CHECK(matches.selected_command() == "build");
    REQUIRE(matches.positionals().size() == 1);
    CHECK(matches.positionals()[0] == "foo.txt");
  }

  SECTION("Help after a subcommand renders that subcommand") {
    Parser parser = make_parser();
    const std::string_view args[] = {"app", "build", "--help"};
    auto result = parser.try_parse(args);
    REQUIRE(result.is_help());
    CHECK(std::move(result).unwrap_help().find("Build the project") !=
          std::string::npos);
  }

  SECTION("Required args are validated on the selected subcommand") {
    Parser parser = make_parser();
    Matches matches;
    const std::string_view args[] = {"app", "run"};
    CHECK(parser.parse(args, &matches) == ParseStatus::Error);
    REQUIRE(!parser.errors().empty());
    CHECK(parser.errors()[0].code == ErrorCode::MissingRequiredArgument);
    CHECK(parser.errors()[0].argument_index == NO_ARGUMENT_INDEX);
    CHECK(parser.errors()[0].value_index == NO_ARGUMENT_INDEX);

    Parser ok_parser = make_parser();
    Matches ok_matches;
    const std::string_view ok_args[] = {"app", "run", "--target", "x"};
    REQUIRE(ok_parser.parse(ok_args, &ok_matches) == ParseStatus::Success);
    CHECK(ok_matches.selected_command() == "run");
  }

  SECTION("Nested subcommands descend level by level") {
    Parser parser = Parser(
        CommandBuilder("app", "1.0.0")
            .add_subcommand(CommandBuilder("remote")
                                .add_subcommand(CommandBuilder("add").build())
                                .build())
            .build());
    Matches matches;
    const std::string_view args[] = {"app", "remote", "add"};
    REQUIRE(parser.parse(args, &matches) == ParseStatus::Success);
    REQUIRE(matches.command_path().size() == 2);
    CHECK(matches.command_path()[0] == "remote");
    CHECK(matches.selected_command() == "add");
  }

  SECTION("No subcommand leaves the path empty") {
    Parser parser = make_parser();
    Matches matches;
    const std::string_view args[] = {"app", "--verbose"};
    REQUIRE(parser.parse(args, &matches) == ParseStatus::Success);
    CHECK(matches.command_path().empty());
    CHECK(matches.selected_command().empty());
  }
}

}  // namespace arg
