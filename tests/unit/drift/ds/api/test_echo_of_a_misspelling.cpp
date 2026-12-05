#include <gtest/gtest.h>

#include <string>

#include "drift/ds/api/EchoOfAMisspelling.hpp"

using drift::core::parse::FileError;
using drift::ds::api::EchoOfAMisspelling;

namespace {

// The shop's misspelt Shelf (DS-875, NEW-25), with the errors worded as the parser words them.
const std::string kText =
    "package p {\n  module m {\n    clas Shelf {\n      - owns many boxes: std::vector<Box>\n"
    "      + pick(item: std::string) -> bool\n    }\n    dataclass Box {\n      + item: std::string\n"
    "      + units: int\n    }\n    class Desk {\n      oops\n    }\n  }\n}\n";
const std::string kModule = "class, constraint, dataclass, definition, enum, function, interface, module, +, -";
const FileError kOpener{3, 5, "unexpected `clas Shelf {` in a module; it takes " + kModule};

}  // namespace

TEST(TestEchoOfAMisspelling, OnlyAMisspeltOpenerHasAnEcho) {
  EXPECT_TRUE(EchoOfAMisspelling::of(kOpener, kText).has_value());
  // a word the place takes is no misspelling, whatever follows it
  EXPECT_FALSE(EchoOfAMisspelling::of({3, 5, "unexpected `class Shelf {` in a module; it takes " + kModule}, kText));
  EXPECT_FALSE(EchoOfAMisspelling::of({3, 5, "unexpected `+ pick(` in a module; it takes " + kModule}, kText));  // no block
  EXPECT_FALSE(EchoOfAMisspelling::of({3, 5, "missing `}` in a module"}, kText));
}

TEST(TestEchoOfAMisspelling, WhatTheParserReadsWronglyUntilTheBlockAroundClosesEchoesIt) {
  const auto echo = EchoOfAMisspelling::of(kOpener, kText);
  ASSERT_TRUE(echo.has_value());
  EXPECT_TRUE(echo->echoes({5, 7, "unexpected `+ pick(` in a module; it takes " + kModule}));               // in the block never seen
  EXPECT_TRUE(echo->echoes({7, 5, "unexpected `dataclass Box {` in a module; it takes module, package"}));  // a word taken
  EXPECT_TRUE(echo->echoes({9, 7, "unexpected `+` in a package; it takes module, package"}));               // placed elsewhere
  EXPECT_FALSE(echo->echoes({12, 7, "unexpected `oops` in a module; it takes " + kModule}));                // a mistake of its own
  EXPECT_FALSE(echo->echoes({16, 1, "unexpected `+` in a package; it takes module"}));                      // after the block around it
}
