// @verifies VER-00780-1
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// One of the language's annotations written after a type on the same line (REQ-00780-1).
class TestAnnotationInType : public ::testing::Test {
 protected:
  /// The lines E-ANNOTATION-IN-TYPE is said at, of a module with this body, whose first line is line 3.
  std::vector<int> lines(const std::string& body) const {
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("a.ds", "package p {\n  module m {\n" + body + "\n  }\n}\n");
    EXPECT_FALSE(file.hasSyntaxErrors) << body << ": " << file.errorDetail;
    binder.bind(file);
    std::vector<int> out;
    for (const auto& f : model.findings())
      if (f.code == "E-ANNOTATION-IN-TYPE") out.push_back(f.location.line);
    return out;
  }
  const drift::ds::model::Metamodel metamodel;
};

using Lines = std::vector<int>;

TEST_F(TestAnnotationInType, OneAfterATypeIsReportedOnItsLine) {
  for (const char* member :
       {"+ total() -> int @requirement REQ-00001-1", "- owns q: List<int> @requirement REQ-00001-1", "+ n: int @constraint CST-00001-1",
        "+ n: int@requirement REQ-00001-1", "+ f(a: int @requirement REQ-00001-1) -> int"})
    EXPECT_EQ(lines(std::string("class C {\n+ first: int\n") + member + "\n}"), Lines{5}) << member;
  EXPECT_EQ(lines("function f() -> int @requirement REQ-00001-1"), Lines{3});
  EXPECT_EQ(lines("class B {\n}\nclass C : B @requirement REQ-00001-1 {\n}"), Lines{5});
}

TEST_F(TestAnnotationInType, TheCodesOwnAreNot) {
  for (const char* member : {"+ a: some @unchecked Sendable", "+ b: String @Nullable []", "+ h() -> String @nullable fails E",
                             "+ i: shop@requirement", "+ j: String @requirement []", "+ c: List<@NonNull String>", "+ d: @requirement",
                             "+ e: A @ B", "+ g: Literal[\"x @requirement y\"]"})
    EXPECT_EQ(lines(std::string("class C {\n") + member + "\n}"), Lines{}) << member;
  // on a line of its own it is the class's, as ever
  EXPECT_EQ(lines("class C {\n+ n: int\n@requirement REQ-00001-1\n}"), Lines{});
}

}  // namespace
