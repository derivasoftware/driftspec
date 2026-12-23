// @verifies VER-01601-1
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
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

/// What is built and shipped (DS-894, DS-950): a deployment with its kind and version, the modules and
/// deployments it nests, and the ones it holds from elsewhere with @contains, each one entity with one home.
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

// @verifies VER-01600-1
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

// @verifies VER-01600-1
TEST_F(TestDeployments, WhatADeploymentNestsHasItsHomeThere) {
  load(kShop);
  ASSERT_NE(model.find("app@tool::plugins"), nullptr);
  EXPECT_EQ(model.index().parent("app@tool::plugins"), "app@tool");
}

TEST_F(TestDeployments, ACapturedModuleIsHeldByTheDeploymentAndKeepsItsOneHome) {
  load(kShop);
  EXPECT_TRUE(holds("core@libcore", "core@memory"));
  EXPECT_TRUE(holds("app@tool", "core@libcore"));  // a deployment captures a deployment
  // one entity, one parent in the tree: where it is declared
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

// @verifies VER-01602-1
TEST_F(TestDeployments, ACaptureOfWhatNobodyDeclaresIsSaid) {
  load(
      "package p {\n"
      "  deployment d {\n"
      "    kind: library\n"
      "    @contains p@nowhere\n"
      "  }\n"
      "}\n");
  const auto said = messages("E-CAPTURE-UNKNOWN");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_NE(said[0].find("p@nowhere, which p@d holds with @contains, is declared nowhere"), std::string::npos) << said[0];
  EXPECT_TRUE(messages("W-REF-UNDECLARED").empty());
  EXPECT_EQ(model.find("p@nowhere"), nullptr);  // nothing expected in its place: a deployment ships what is designed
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
  // only a deployment captures (DS-950); a package's captures are DS-894's, not read yet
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

// @verifies VER-01602-1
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

// @verifies VER-01602-1
TEST_F(TestDeployments, CapturesThatHoldEachOtherAreSaidOnce) {
  load(
      "package p {\n"
      "  deployment a {\n"
      "    kind: bundle\n"
      "    @contains p@b\n"
      "  }\n"
      "  deployment b {\n"
      "    kind: bundle\n"
      "    @contains p@c\n"
      "  }\n"
      "  deployment c {\n"
      "    kind: bundle\n"
      "    @contains p@a\n"
      "  }\n"
      "  deployment alone {\n"
      "    kind: bundle\n"
      "    @contains p@alone\n"
      "  }\n"
      "}\n");
  const auto said = messages("E-CONTAINS-CYCLE");
  ASSERT_EQ(said.size(), 2u);
  EXPECT_EQ(said[0], "p@a holds p@b holds p@c holds p@a: a deployment cannot hold what holds it") << said[0];
  EXPECT_EQ(said[1], "p@alone holds p@alone: a deployment cannot hold what holds it") << said[1];
}

// @verifies VER-01602-1
TEST_F(TestDeployments, ABoxCapturedTwiceByOneDeploymentIsSaidAndHeldOnce) {
  load(
      "package p {\n"
      "  module m { }\n"
      "  deployment d {\n"
      "    kind: library\n"
      "    @contains p@m\n"
      "    @contains p@m\n"
      "    module own { }\n"
      "    @contains p@d::own\n"
      "  }\n"
      "}\n");
  const auto said = messages("W-CAPTURE-REPEATED");
  ASSERT_EQ(said.size(), 2u);
  EXPECT_NE(said[0].find("p@d already holds p@m"), std::string::npos) << said[0];       // written twice
  EXPECT_NE(said[1].find("p@d already holds p@d::own"), std::string::npos) << said[1];  // it nests it
  int held = 0;
  for (const auto& r : model.index().fromOfKind("p@d", "contains")) held += r.to == "p@m";
  EXPECT_EQ(held, 1);
}

// @verifies VER-01603-1
TEST_F(TestDeployments, AKindOutsideLibraryExecutableAndBundleIsSaid) {
  load(
      "package p {\n"
      "  deployment d {\n"
      "    kind: service\n"
      "  }\n"
      "}\n");
  const auto said = messages("W-FIELD-VALUE");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_NE(said[0].find("has kind: service, which is none of library, executable, bundle"), std::string::npos) << said[0];
}

TEST_F(TestDeployments, ACapturePatternHoldsTheModulesAndDeploymentsItsBoxNestsAndNoDeeper) {
  load(
      "package core {\n"
      "  module memory {\n"
      "    module pool { }\n"
      "    module arena {\n"
      "      module deep { }\n"
      "    }\n"
      "    class Region { }\n"
      "  }\n"
      "  deployment shelf {\n"
      "    kind: bundle\n"
      "    deployment parts {\n"
      "      kind: library\n"
      "    }\n"
      "    module tools { }\n"
      "  }\n"
      "}\n"
      "package app {\n"
      "  deployment tool {\n"
      "    kind: executable\n"
      "    @contains core@memory::*\n"
      "    @contains core@shelf::*\n"
      "  }\n"
      "}\n");
  EXPECT_TRUE(holds("app@tool", "core@memory::pool"));
  EXPECT_TRUE(holds("app@tool", "core@memory::arena"));
  EXPECT_FALSE(holds("app@tool", "core@memory::arena::deep"));  // its direct children only
  EXPECT_FALSE(holds("app@tool", "core@memory::Region"));       // modules and deployments only
  EXPECT_TRUE(holds("app@tool", "core@shelf::parts"));          // a deployment's: its deployments and modules
  EXPECT_TRUE(holds("app@tool", "core@shelf::tools"));
  EXPECT_FALSE(holds("app@tool", "core@shelf"));
  EXPECT_TRUE(model.findings().empty()) << model.findings().front().message;
}

// @verifies VER-01602-1
TEST_F(TestDeployments, APatternThatMatchesNothingIsSaid) {
  load(
      "package core {\n"
      "  module empty {\n"
      "    class C { }\n"
      "  }\n"
      "  deployment d {\n"
      "    kind: library\n"
      "    @contains core@empty::*\n"
      "    @contains core@nothing::*\n"
      "  }\n"
      "}\n");
  const auto said = messages("E-CAPTURE-UNKNOWN");
  ASSERT_EQ(said.size(), 2u);
  EXPECT_NE(said[0].find("core@empty::*, which core@d holds with @contains, matches nothing: core@empty nests no module or deployment"),
            std::string::npos)
      << said[0];
  EXPECT_NE(said[1].find("core@nothing, which core@d holds with @contains, is declared nowhere"), std::string::npos) << said[1];
}

TEST_F(TestDeployments, APathThroughTwoCapturesOfOneNameIsAmbiguous) {
  // lib captures ds::render and core::render: lib::render::Pen is either Pen, so it names neither
  load(
      "package core {\n"
      "  module render {\n"
      "    class Pen { }\n"
      "  }\n"
      "}\n"
      "package ds {\n"
      "  module render {\n"
      "    class Pen { }\n"
      "  }\n"
      "  deployment lib {\n"
      "    kind: library\n"
      "    @contains ds@render\n"
      "    @contains core@render\n"
      "  }\n"
      "  module app {\n"
      "    class Cli {\n"
      "      - refs pen_: ds@lib::render::Pen\n"
      "    }\n"
      "  }\n"
      "}\n");
  const auto said = messages("W-NAME-AMBIGUOUS");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_NE(said[0].find("names 2 entities, through captures of one name: ds@render::Pen, core@render::Pen"), std::string::npos) << said[0];
  EXPECT_TRUE(model.index().fromOfKind("ds@app::Cli::pen_", "refs").empty());  // it relates neither
}

// @verifies VER-01602-1
TEST_F(TestDeployments, TheCaptureFindingsBindWhatTheyName) {
  load(
      "package p {\n"
      "  module m { }\n"
      "  module empty {\n"
      "    class C { }\n"
      "  }\n"
      "  deployment a {\n"
      "    kind: bundle\n"
      "    @contains p@b\n"
      "    @contains p@m\n"
      "    @contains p@m\n"
      "    @contains p@empty::*\n"
      "  }\n"
      "  deployment b {\n"
      "    kind: bundle\n"
      "    @contains p@a\n"
      "  }\n"
      "}\n");
  std::map<std::string, std::vector<std::string>> bound;  // what each reads: its subject, then what it binds
  for (const auto& f : model.findings()) {
    bound[f.code] = f.bound;
    if (f.code == "E-CONTAINS-CYCLE") bound[f.code].push_back(f.subject);
  }
  EXPECT_EQ(bound["W-CAPTURE-REPEATED"], (std::vector<std::string>{"p@m"}));
  EXPECT_EQ(bound["E-CAPTURE-UNKNOWN"], (std::vector<std::string>{"p@empty"}));
  const auto& cycle = bound["E-CONTAINS-CYCLE"];
  EXPECT_NE(std::find(cycle.begin(), cycle.end(), "p@a"), cycle.end());
  EXPECT_NE(std::find(cycle.begin(), cycle.end(), "p@b"), cycle.end());
}

}  // namespace
