#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The engine in process (REQ-00085-2): a workspace as text in, the JSON of the command line out.
class TestApi : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::api::Files files{{"a.ds", "package p {\n  module m {\n    class C {\n      + go() -> none\n    }\n  }\n}\n"}};
};

TEST_F(TestApi, ACleanWorkspaceChecksWithNoFindingAndItsCounts) {
  const auto out = nlohmann::json::parse(drift::ds::api::Api(metamodel).check(files));
  EXPECT_TRUE(out["findings"].empty());
  EXPECT_EQ(out["errors"], 0);
  EXPECT_GT(out["entities"].get<int>(), 3);
}

/// A file gives E-SYNTAX when it does not parse or nests deeper than the 400 blocks a file may (REQ-00785-1); one that
/// reads gives none. What ds history asks of a file a retired construct was taken out of (DS-1248, REQ-01696-1).
TEST_F(TestApi, AFileBreaksSyntaxWhenItDoesNotParseOrNestsTooDeep) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  EXPECT_FALSE(drift::ds::api::Api::breaksSyntax(parser.parseText("a.ds", files.at("a.ds"))));
  EXPECT_TRUE(drift::ds::api::Api::breaksSyntax(parser.parseText("b.ds", "package p {\n  module m {\n")));
  std::string deep = "package p {\n";  // a package, 399 modules and a class: 401 blocks
  for (int i = 0; i < 399; ++i) deep += "module m" + std::to_string(i) + " {\n";
  deep += "class C { }\n";
  for (int i = 0; i < 399; ++i) deep += "}\n";
  const drift::core::parse::ParsedFile tooDeep = parser.parseText("c.ds", deep + "}\n");
  EXPECT_FALSE(tooDeep.hasSyntaxErrors);
  EXPECT_TRUE(drift::ds::api::Api::breaksSyntax(tooDeep));
}

TEST_F(TestApi, TheModelExportsItsEntitiesByIdentity) {
  const auto out = nlohmann::json::parse(drift::ds::api::Api(metamodel).exportModel(files));
  bool found = false;
  for (const auto& e : out["entities"]) found |= e["id"] == "p@m::C";
  EXPECT_TRUE(found);
}

TEST_F(TestApi, WhatTheGrammarTakesInAModuleIsWhatAModuleHolds) {
  const auto words = nlohmann::json::parse(drift::ds::api::Api::expectedAt("package p {\n  module m {\n    \n  }\n}\n", 2, 4));
  EXPECT_NE(std::find(words.begin(), words.end(), "class"), words.end());
  EXPECT_NE(std::find(words.begin(), words.end(), "function"), words.end());
}

/// The steps of the check a load runs, chosen by the Api for what the load is to give (DS-376).
class TestApiSteps : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model bound{metamodel};
  const std::vector<drift::ds::check::Step> every{
      drift::ds::check::Step::Linker,      drift::ds::check::Step::Behaviour,    drift::ds::check::Step::Derivation,
      drift::ds::check::Step::Failures,    drift::ds::check::Step::Interfaces,   drift::ds::check::Step::UseCases,
      drift::ds::check::Step::Diagrams,    drift::ds::check::Step::Scenarios,    drift::ds::check::Step::FailureChecks,
      drift::ds::check::Step::Structure,   drift::ds::check::Step::Dependencies, drift::ds::check::Step::Rules,
      drift::ds::check::Step::Levels,      drift::ds::check::Step::States,       drift::ds::check::Step::Order,
      drift::ds::check::Step::Walkthroughs};

  /// A workspace with a class diagram and a table written as rows and columns, bound and not yet checked.
  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(bound, metamodel);
    binder.bind(parser.parseText("a.ds",
                                 "package p {\n  module m {\n    class C {\n      + go() -> none\n    }\n  }\n}\n"
                                 "diagram CL_M {\n  kind: class\n  include: p@m::*\n}\n"
                                 "diagram T_Classes {\n  kind: table\n  for class c in p\n  column class: c.name\n}\n"));
  }
  std::vector<drift::ds::check::Step> chosen(drift::ds::api::Output output, const std::string& diagram) const {
    const drift::ds::check::Selection selection = drift::ds::api::Api::stepsFor(output, bound, diagram);
    std::vector<drift::ds::check::Step> out;
    for (const auto step : every)
      if (selection.has(step)) out.push_back(step);
    return out;
  }
};

TEST_F(TestApiSteps, TheFindingsTheModelTheAnswersAndTheViewerRunEveryStep) {
  // ds check, ds export (and a workspace kept for many questions), ds query, ds render -f html or json
  for (const auto output :
       {drift::ds::api::Output::Findings, drift::ds::api::Output::Model, drift::ds::api::Output::Answers, drift::ds::api::Output::Viewer}) {
    EXPECT_EQ(chosen(output, ""), every);
    EXPECT_EQ(chosen(output, "CL_M"), every);  // the diagram a viewer opens framed on changes nothing
  }
}

TEST_F(TestApiSteps, ADrawingRunsOnlyTheStepsThatWriteWhatItShows) {
  // ds render -f svg, text, cells, ir or layout: the relations, the calls and couplings, the stereotypes
  const std::vector<drift::ds::check::Step> drawing{drift::ds::check::Step::Linker, drift::ds::check::Step::Behaviour,
                                                    drift::ds::check::Step::Derivation};
  EXPECT_EQ(chosen(drift::ds::api::Output::Drawing, "CL_M"), drawing);
  EXPECT_EQ(chosen(drift::ds::api::Output::Drawing, "diagram:CL_M"), drawing);
  EXPECT_EQ(chosen(drift::ds::api::Output::Drawing, "CL_Nothing"), drawing);  // no such diagram: nothing to draw, nothing more
}

TEST_F(TestApiSteps, ATableWrittenAsRowsAndColumnsIsDrawnWithTheRules) {
  const std::vector<drift::ds::check::Step> table{drift::ds::check::Step::Linker, drift::ds::check::Step::Behaviour,
                                                  drift::ds::check::Step::Derivation, drift::ds::check::Step::Rules};
  EXPECT_EQ(chosen(drift::ds::api::Output::Drawing, "T_Classes"), table);
  EXPECT_EQ(chosen(drift::ds::api::Output::Drawing, "diagram:T_Classes"), table);
}

TEST_F(TestApiSteps, ADrawingLoadedKeepsNoFindingOfAStepItSkips) {
  // a field its kind does not declare is a finding of the structure, which a drawing skips and never prints
  const drift::ds::api::Files files{{"a.ds", "package p {\n  colour: red\n  module m {\n    class C {\n    }\n  }\n}\n"}};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  std::vector<drift::core::parse::ParsedFile> parsed;
  for (const auto& f : files) parsed.push_back(parser.parseText(f.first, f.second));
  const drift::ds::api::Api api(metamodel);
  const auto codes = [](const drift::ds::model::Model& model) {
    std::vector<std::string> out;
    for (const auto& f : model.findings()) out.push_back(f.code);
    return out;
  };
  const auto whole = codes(api.load(parsed, drift::ds::api::Output::Findings));
  const auto drawn = codes(api.load(parsed, drift::ds::api::Output::Drawing, "CL_M"));
  EXPECT_EQ(whole, std::vector<std::string>{"W-FIELD-UNKNOWN"});
  EXPECT_TRUE(drawn.empty());
  EXPECT_EQ(codes(api.load(parsed)), whole);  // with nothing said, the whole check
}

}  // namespace
