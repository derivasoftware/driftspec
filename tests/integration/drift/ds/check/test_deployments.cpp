#include <gtest/gtest.h>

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

using drift::ds::model::Kind;

/// What is built and shipped (DS-894 slice 4, DS-950): a deployment with its kind and version, the modules and
/// deployments it nests, and the ones it holds from elsewhere with @contains, each one entity with one home (I2).
class TestDeployments : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds", text));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::vector<std::string> messages(const std::string& code) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.message);
    return out;
  }

  bool holds(const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().fromOfKind(from, "contains"))
      if (r.to == to) return true;
    return false;
  }

  static constexpr const char* kShop =
      "package core {\n"
      "  module memory {\n"
      "    class Region { }\n"
      "  }\n"
      "  module parse {\n"
      "    class Parser {\n"
      "      - refs region_: core@memory::Region\n"
      "    }\n"
      "  }\n"
      "  deployment libcore {\n"
      "    kind: library\n"
      "    @contains core@memory\n"
      "    @contains core@parse\n"
      "  }\n"
      "}\n"
      "package app {\n"
      "  module main {\n"
      "    class Cli {\n"
      "      - refs parser_: app@tool::libcore::parse::Parser\n"
      "    }\n"
      "  }\n"
      "  deployment tool {\n"
      "    kind: executable\n"
      "    version: 1.2.0\n"
      "    @contains app@main\n"
      "    @contains core@libcore\n"
      "    module plugins { }\n"
      "  }\n"
      "}\n";
};

TEST_F(TestDeployments, ADeploymentIsABoxWithItsKindAndItsVersionAsWritten) {
  load(kShop);
  const auto* tool = model.find("app@tool");
  ASSERT_NE(tool, nullptr);
  EXPECT_EQ(tool->kind, Kind::Deployment);
  EXPECT_EQ(tool->field("kind"), "executable");
  EXPECT_EQ(tool->field("version"), "1.2.0");
  EXPECT_EQ(model.find("core@libcore")->field("version"), "");  // a version only when written
  EXPECT_TRUE(model.findings().empty()) << model.findings().front().message;
}

TEST_F(TestDeployments, WhatADeploymentNestsHasItsHomeThere) {
  load(kShop);
  ASSERT_NE(model.find("app@tool::plugins"), nullptr);
  EXPECT_EQ(model.index().parent("app@tool::plugins"), "app@tool");
}

TEST_F(TestDeployments, ACapturedModuleIsHeldByTheDeploymentAndKeepsItsOneHome) {
  load(kShop);
  EXPECT_TRUE(holds("core@libcore", "core@memory"));
  EXPECT_TRUE(holds("app@tool", "core@libcore"));  // a deployment captures a deployment
  // one entity, one parent in the tree: where it is declared (I2)
  EXPECT_EQ(model.index().parent("core@memory"), "core");
  EXPECT_EQ(model.index().parent("core@libcore"), "core");
  EXPECT_EQ(model.index().parent("app@main"), "app");
}

TEST_F(TestDeployments, APathThroughCapturesNamesTheOneEntity) {
  load(kShop);
  // app@tool::libcore::parse::Parser is core@parse::Parser, reached through two captures
  bool related = false;
  for (const auto& r : model.index().fromOfKind("app@main::Cli::parser_", "refs")) related |= r.to == "core@parse::Parser";
  EXPECT_TRUE(related);
  EXPECT_EQ(model.find("app@tool::libcore::parse::Parser"), nullptr);  // no second entity
  EXPECT_TRUE(model.findings().empty()) << model.findings().front().message;
}

TEST_F(TestDeployments, ACaptureOfWhatNobodyDeclaresIsSaidWithTheUnresolvedNameCode) {
  load(
      "package p {\n"
      "  deployment d {\n"
      "    kind: library\n"
      "    @contains p@nowhere\n"
      "  }\n"
      "}\n");
  const auto said = messages("W-REF-UNDECLARED");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_NE(said[0].find("p@nowhere is referenced by p@d"), std::string::npos) << said[0];
}

TEST_F(TestDeployments, ADeploymentCapturesModulesAndDeploymentsAndNoClass) {
  load(
      "package p {\n"
      "  module m {\n"
      "    class C { }\n"
      "  }\n"
      "  deployment d {\n"
      "    kind: library\n"
      "    @contains p@m::C\n"
      "  }\n"
      "}\n");
  const auto said = messages("E-RELATION-KIND");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_NE(said[0].find("p@d contains p@m::C, a class"), std::string::npos) << said[0];
  EXPECT_FALSE(holds("p@d", "p@m::C"));
}

TEST_F(TestDeployments, OnlyADeploymentCapturesInThisSlice) {
  // a package or a module that captures is slice 5 (DS-894) and the Owner's (DS-950 Q5)
  load(
      "package p {\n"
      "  module a { }\n"
      "  module b {\n"
      "    @contains p@a\n"
      "  }\n"
      "}\n");
  const auto said = messages("E-RELATION-KIND");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_NE(said[0].find("only a deployment holds with @contains"), std::string::npos) << said[0];
  EXPECT_FALSE(holds("p@b", "p@a"));
}

TEST_F(TestDeployments, CapturesThatHoldEachOtherEndEveryWalk) {
  load(
      "package p {\n"
      "  deployment a {\n"
      "    @contains p@b\n"
      "  }\n"
      "  deployment b {\n"
      "    @contains p@a\n"
      "  }\n"
      "  module m {\n"
      "    class C {\n"
      "      - refs x_: p@a::b::a::b::a::nothing\n"
      "    }\n"
      "  }\n"
      "}\n");
  EXPECT_EQ(model.index().parent("p@a"), "p");
  EXPECT_EQ(model.index().parent("p@b"), "p");
}

// The cases below need a word the Owner has not given yet (DS-950, open questions for the Owner): each waits, skipped,
// with the question it waits on.

TEST_F(TestDeployments, TodoQ3_CapturesThatHoldEachOtherAreSaid) {
  GTEST_SKIP() << "DS-950 Q3: a capture cycle needs a finding code of its own (E-CONTAINS-CYCLE proposed)";
}

TEST_F(TestDeployments, TodoQ3_ABoxCapturedTwiceByOneDeploymentIsSaid) {
  GTEST_SKIP() << "DS-950 Q3: a repeated capture needs a finding code of its own (W-CAPTURE-REPEATED proposed)";
}

TEST_F(TestDeployments, TodoQ4_AKindOutsideLibraryExecutableAndBundleIsSaid) {
  GTEST_SKIP() << "DS-950 Q4: kind: is an open label today; closed, another word would be W-FIELD-VALUE";
}

TEST_F(TestDeployments, TodoQ2_ACapturePatternHoldsEveryModuleItMatches) {
  GTEST_SKIP() << "DS-950 Q2: @contains takes exact paths; patterns (core@*) and their depth are the Owner's";
}

}  // namespace
