// @verifies VER-00089-1
#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A syntax error says where it sits and what the place takes (REQ-00080-1), so a newcomer can
/// correct it without guessing the grammar.
class TestSyntaxErrors : public ::testing::Test {
 protected:
  static std::string detailOf(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    const auto file = parser.parseText("x.ds", text);
    EXPECT_TRUE(file.hasSyntaxErrors);
    return file.errorDetail;
  }
};

TEST_F(TestSyntaxErrors, AWordTheGrammarDoesNotTakeNamesWhatTheModuleTakes) {
  const std::string detail = detailOf("package p {\n  module m {\n    clas A { }\n  }\n}\n");
  EXPECT_NE(detail.find("unexpected `clas A { }` in a module"), std::string::npos) << detail;
  EXPECT_NE(detail.find("it takes class, constraint, dataclass"), std::string::npos) << detail;
}

TEST_F(TestSyntaxErrors, ADeclarationAnInterfaceDoesNotHoldNamesWhatItHolds) {
  // a class is no part of an interface: it takes operations, annotations and fields
  const std::string detail = detailOf("package p {\n  interface i {\n    class A { }\n  }\n}\n");
  EXPECT_NE(detail.find("unexpected `class A { }` in an interface"), std::string::npos) << detail;
  EXPECT_NE(detail.find("it takes operation, @annotation, key: value"), std::string::npos) << detail;
}

}  // namespace
