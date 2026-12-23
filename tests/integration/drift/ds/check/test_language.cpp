// @verifies VER-00093-1
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// What each package and module is written in (REQ-00084-1): written once, held by what it holds,
/// said again only where it changes; one ds does not know is a finding.
class TestLanguage : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("l.ds", text);
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::string languageOf(const std::string& id) const {
    const drift::ds::model::Entity* e = model.find(id);
    if (!e) return "?";
    const auto it = e->fields.find("language");
    return it == e->fields.end() ? "" : it->second;
  }
};

TEST_F(TestLanguage, WhatABoxHoldsIsWrittenInItsLanguageUnlessItSaysOtherwise) {
  load(
      "package shop {\n  language: cpp\n  module store {\n    class Cart { }\n  }\n"
      "  module web {\n    language: python\n    module views { }\n  }\n}\n");
  EXPECT_EQ(languageOf("shop"), "cpp");
  EXPECT_EQ(languageOf("shop@store"), "cpp");          // held
  EXPECT_EQ(languageOf("shop@web"), "python");         // said otherwise
  EXPECT_EQ(languageOf("shop@web::views"), "python");  // held from where it changed
  EXPECT_TRUE(model.findings().empty()) << model.findings().front().message;
}

TEST_F(TestLanguage, ABoxThatSaysNothingAndHoldsNothingThatSaysHasNoLanguage) {
  load("package shop {\n  module store { }\n}\n");
  EXPECT_EQ(languageOf("shop@store"), "");
  EXPECT_TRUE(model.findings().empty());
}

/// Any language may be said, also one ds does not read yet (DS-584); a name no language has, a misspelling of a
/// well-known one, or two at once is W-LANGUAGE-UNKNOWN.
TEST_F(TestLanguage, AnyLanguageMayBeSaidAndANameThatIsNoneOrAMisspellingOrTwoAtOnceIsAFinding) {
  load(
      "package shop {\n  module old {\n    language: cobol\n  }\n  module pool {\n    language: erlang\n  }\n"
      "  module rules {\n    language: prolog\n  }\n  module net {\n    language: go\n  }\n"
      "  module script {\n    language: python3\n  }\n  module typo {\n    language: pyhton\n  }\n"
      "  module spaced {\n    language: Visual Basic\n  }\n  module twice {\n    language: cpp\n  }\n"
      "  module twice {\n    language: python\n  }\n}\n");
  std::vector<std::string> unknown;
  for (const auto& f : model.findings())
    if (f.code == "W-LANGUAGE-UNKNOWN") unknown.push_back(f.message);
  std::sort(unknown.begin(), unknown.end());
  ASSERT_EQ(unknown.size(), 3u);
  EXPECT_NE(unknown[0].find("shop@spaced is written in 'Visual Basic', which is no language's name"), std::string::npos) << unknown[0];
  EXPECT_NE(unknown[1].find("shop@twice says two languages"), std::string::npos) << unknown[1];
  EXPECT_NE(unknown[2].find("shop@typo is written in 'pyhton', which looks like a misspelling of python"), std::string::npos) << unknown[2];
  EXPECT_EQ(languageOf("shop@pool"), "erlang");  // said, and held down like any other
  EXPECT_EQ(languageOf("shop@old"), "cobol");
}

/// A package or a module declared again adds its fields up, one rule for both boxes (DS-989): a value already said is
/// kept once, another is joined after it, so two languages are said whichever box is reopened.
// @verifies VER-00958-1
TEST_F(TestLanguage, APackageOrAModuleDeclaredAgainAddsItsFieldsUp) {
  load(
      "package shop {\n  language: cpp\n}\npackage shop {\n  language: python\n}\n"
      "package same {\n  language: cpp\n}\npackage same {\n  language: cpp\n}\n"
      "package home {\n  module twice {\n    language: cpp\n  }\n  module twice {\n    language: python\n  }\n"
      "  module once {\n    language: go\n  }\n  module once {\n    language: go\n  }\n}\n");
  std::vector<std::string> unknown;
  for (const auto& f : model.findings())
    if (f.code == "W-LANGUAGE-UNKNOWN") unknown.push_back(f.message);
  std::sort(unknown.begin(), unknown.end());
  ASSERT_EQ(unknown.size(), 2u);
  EXPECT_EQ(unknown[0].rfind("home@twice says two languages (cpp, python)", 0), 0u) << unknown[0];
  EXPECT_EQ(unknown[1].rfind("shop says two languages (cpp, python)", 0), 0u) << unknown[1];
  EXPECT_EQ(languageOf("same"), "cpp");
  EXPECT_EQ(languageOf("home@once"), "go");
}

}  // namespace
