// Copyright 2026 pugur
// This source code is licensed under the Apache License, Version 2.0
// which can be found in the LICENSE file.

#include "fpag/arg/help_formatter.h"

#include <string>
#include <string_view>

#include "catch2/catch_test_macros.hpp"
#include "fpag/arg/arg.h"
#include "fpag/arg/command.h"
#include "fpag/term/color_style.h"

namespace arg {

namespace {

// Renders `command` with no ancestors and no color.
std::string render(const Command& command) {
  const HelpContext context{command, {}};
  return DefaultHelpFormatter()(context, term::ColorStyle::Off);
}

}  // namespace

TEST_CASE("choices render when no value name is set", "[arg][help]") {
  const Command command = CommandBuilder("app", "1.0.0")
                              .about("app")
                              .add_arg(ArgBuilder("mode")
                                           .choices({"fast", "safe"})
                                           .help("what to do")
                                           .build())
                              .build();
  const std::string text = render(command);
  CHECK(text.find("--mode <fast|safe>") != std::string::npos);
}

TEST_CASE("a value name overrides the choices in help", "[arg][help]") {
  const Command command =
      CommandBuilder("app", "1.0.0")
          .about("app")
          .add_arg(ArgBuilder("target")
                       .choices({"host", "x86_64-unknown-linux-gnu"})
                       .value_name("TRIPLE")
                       .help("the machine to build for")
                       .build())
          .build();
  const std::string text = render(command);
  CHECK(text.find("--target <TRIPLE>") != std::string::npos);
  CHECK(text.find("x86_64-unknown-linux-gnu") == std::string::npos);
}

TEST_CASE("a value name without choices renders it too", "[arg][help]") {
  const Command command =
      CommandBuilder("app", "1.0.0")
          .about("app")
          .add_arg(
              ArgBuilder("output").value_name("FILE").help("where").build())
          .build();
  const std::string text = render(command);
  CHECK(text.find("--output <FILE>") != std::string::npos);
}

TEST_CASE("an argument with neither shows a placeholder", "[arg][help]") {
  const Command command =
      CommandBuilder("app", "1.0.0")
          .about("app")
          .add_arg(ArgBuilder("count").help("how many").build())
          .build();
  const std::string text = render(command);
  CHECK(text.find("--count <value>") != std::string::npos);
}

TEST_CASE("help formatter shows an optional-value flag as optional",
          "[arg][help]") {
  const Command command = CommandBuilder("app", "1.0.0")
                              .about("app")
                              .add_arg(ArgBuilder("level")
                                           .optional_value()
                                           .default_value("brief")
                                           .choices({"brief", "full"})
                                           .help("how much to print")
                                           .build())
                              .build();
  const std::string text = render(command);
  CHECK(text.find("--level[=brief|full]") != std::string::npos);
}

TEST_CASE("help formatter shows the value name of the parser off argument",
          "[arg][help]") {
  // A flag never carries a metavar, choices or not: the flag spelling is
  // the whole spec line for it.
  const Command command =
      CommandBuilder("app", "1.0.0")
          .about("app")
          .add_arg(
              ArgBuilder("verbose").is_flag(true).help("more output").build())
          .build();
  const std::string text = render(command);
  CHECK(text.find("--verbose") != std::string::npos);
  CHECK(text.find("--verbose <") == std::string::npos);
}

}  // namespace arg
