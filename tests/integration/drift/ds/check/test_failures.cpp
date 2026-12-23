// @verifies VER-00126-2
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Query.hpp"
#include "drift/ds/query/Walk.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// Where a failure starts and where it is handled, over tests/corpus/failures (DS-187).
class TestFailures : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/failures")) {
      ASSERT_FALSE(f.hasSyntaxErrors) << f.path << ": " << f.errorDetail;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  /// What a path takes, a call by its operation, an ending by what it gives back or fails with.
  std::vector<std::string> path(const std::string& sequence, const std::string& scenario) const {
    std::vector<std::string> out;
    for (const auto& t : drift::ds::query::Walker(model).steps(sequence, scenario)) {
      const drift::ds::model::Entity& m = *model.find(t.message);
      if (!m.field("fails").empty())
        out.push_back("fail " + m.field("fails"));
      else if (m.field("return") == "true")
        out.push_back("return " + m.field("result"));
      else
        out.push_back(m.field("op"));
    }
    return out;
  }
};

TEST_F(TestFailures, TheExampleReportsNothingButTheFailuresItsSignaturesMisstate) {
  for (const auto& f : model.findings())  // and what its use cases' outcomes misstate of them (DS-467)
    EXPECT_TRUE(f.code.rfind("W-FAILURE-", 0) == 0 || f.code.rfind("W-OUTCOME-FAILURE-", 0) == 0) << f.code << " " << f.message;
}

TEST_F(TestFailures, APathThatFailsEndsThereWithTheFailuresName) {
  EXPECT_EQ(path("shelf@books::Parser::parse::sequence", "broken"), (std::vector<std::string>{"fail ParseError"}));
  EXPECT_EQ(path("shelf@books::Parser::parse::sequence", ""), (std::vector<std::string>{"return book"}));
}

TEST_F(TestFailures, AnAttemptRunsOnEveryPathAndAHandlerOnlyOnThePathThatNamesIt) {
  const std::string load = "shelf@books::Loader::load::sequence";
  EXPECT_EQ(path(load, ""), (std::vector<std::string>{"read", "parse", "return book"}));               // the default path does not fail
  EXPECT_EQ(path(load, "unreadable"), (std::vector<std::string>{"read", "parse", "fail LoadError"}));  // translated
  EXPECT_EQ(path(load, "busy"), (std::vector<std::string>{"read", "parse", "last", "return book"}));   // resolved
}

TEST_F(TestFailures, AHandlerKeepsTheFailureItHandles) {
  int handlers = 0;
  for (const auto& pair : model.entities()) {
    const drift::ds::model::Entity& f = pair.second;
    if (f.kind != drift::ds::model::Kind::Frame || f.field("kind") != "handler" || f.scope != "shelf@books::Loader::load::sequence")
      continue;
    ++handlers;
    EXPECT_TRUE(f.field("failure") == "IoError" || f.field("failure") == "Busy") << f.field("failure");
  }
  EXPECT_EQ(handlers, 2);
}

TEST_F(TestFailures, TheSequenceDiagramDrawsTheFailureAndTheHandlers) {
  const std::string ir = drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:SEQ_Load");
  EXPECT_NE(ir.find("fail LoadError"), std::string::npos);
  EXPECT_NE(ir.find("on IoError"), std::string::npos);
  EXPECT_NE(ir.find("on Busy"), std::string::npos);
}

/// What escapes each operation (DS-188): a failure goes up to every caller that does not handle it.
// @verifies VER-00127-2
TEST_F(TestFailures, AFailureEscapesEveryCallerThatDoesNotHandleIt) {
  EXPECT_EQ(model.find("shelf@books::Parser::parse")->field("escapes"), "ParseError");
  EXPECT_EQ(model.find("shelf@books::Loader::load")->field("escapes"), "LoadError, ParseError");  // IoError is handled
  EXPECT_EQ(model.find("shelf@books::Loader::open")->field("escapes"), "LoadError, ParseError");
  EXPECT_EQ(model.find("shelf@books::Shelf::show")->field("escapes"), "");  // both handled
  EXPECT_EQ(model.find("shelf@books::Cache::last")->field("escapes"), "");  // no behaviour, no signature: taken not to fail
}

// @verifies VER-00127-2
TEST_F(TestFailures, EachEscapeKeepsThePathItComesUpByAndTheScenarioItStartsIn) {
  EXPECT_EQ(model.find("shelf@books::Loader::open")->field("escape.ParseError"),
            "shelf@books::Loader::open -> shelf@books::Loader::load -> shelf@books::Parser::parse"
            " from shelf@books::Parser::parse::sequence/broken");
  EXPECT_EQ(model.find("shelf@books::Loader::load")->field("escape.LoadError"),
            "shelf@books::Loader::load from shelf@books::Loader::load::sequence/unreadable");  // a handler's own failure
}

// @verifies VER-00127-2
TEST_F(TestFailures, TheQueryAnswersWhatEscapesAnOperationByWhereEachStarts) {
  const auto answers = drift::ds::query::Query(model, metamodel).ask("failures", "shelf@books::Loader::open");
  ASSERT_EQ(answers.size(), 2u);
  EXPECT_EQ(answers[0].kind, "failure");
  EXPECT_EQ(answers[0].id, "shelf@books::Loader::load");
  EXPECT_EQ(answers[0].detail.rfind("LoadError: ", 0), 0u);
  EXPECT_EQ(answers[1].id, "shelf@books::Parser::parse");
  EXPECT_TRUE(drift::ds::query::Query(model, metamodel).ask("failures", "shelf@books::Shelf::show").empty());
}

/// What a signature promises (DS-189): fails A, B or fails nothing, held to what escapes.
class TestFailurePromises : public TestFailures {
 protected:
  std::vector<std::string> said(const std::string& code, const std::string& about) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code && f.message.rfind(about + " ", 0) == 0) out.push_back(f.message);
    return out;
  }
};

// @verifies VER-00128-1
TEST_F(TestFailurePromises, WhatEscapesAndTheSignatureDoesNotSayIsAFinding) {
  const auto open = said("W-FAILURE-UNDECLARED", "shelf@books::Loader::open");
  ASSERT_EQ(open.size(), 1u);
  EXPECT_NE(open[0].find("lets ParseError escape"), std::string::npos);
  EXPECT_TRUE(said("W-FAILURE-UNDECLARED", "shelf@books::Loader::load").empty());  // it says both
  EXPECT_TRUE(said("W-FAILURE-UNDECLARED", "shelf@books::Shelf::show").empty());   // fails nothing, and nothing escapes
}

// @verifies VER-00128-1
TEST_F(TestFailurePromises, WhatTheSignatureSaysAndNoPathFailsWithIsAFinding) {
  const auto parse = said("W-FAILURE-UNREACHED", "shelf@books::Parser::parse");
  ASSERT_EQ(parse.size(), 1u);
  EXPECT_NE(parse[0].find("Timeout"), std::string::npos);
}

// @verifies VER-00128-1
TEST_F(TestFailurePromises, AnOperationWithNoBehaviourFailsAsItsSignatureSays) {
  EXPECT_EQ(model.find("shelf@books::Files::read")->field("escapes"), "Busy, IoError");
  EXPECT_TRUE(said("W-FAILURE-UNREACHED", "shelf@books::Files::read").empty());                   // nothing to hold it to
  EXPECT_EQ(model.find("shelf@books::Loader::load")->field("escapes"), "LoadError, ParseError");  // IoError handled
}

// @verifies VER-00128-1
TEST_F(TestFailurePromises, ABoundarySaysWhatEscapesItOrNothingMay) {
  EXPECT_EQ(said("W-FAILURE-UNDECLARED", "shelf@library::open").size(), 2u);  // LoadError and ParseError, said by no one
  EXPECT_TRUE(said("W-FAILURE-UNDECLARED", "shelf@library::show").empty());   // nothing escapes it
  // a use case writes no signature: what escapes its scenario is said there, never as a field it lacks (DS-434)
  const auto read = said("W-FAILURE-UNDECLARED", "UC-00001-1");
  ASSERT_EQ(read.size(), 2u);
  EXPECT_NE(read[0].find("lets LoadError escape"), std::string::npos);
  EXPECT_EQ(model.find("UC-00001-1")->field("escapes"), "LoadError, ParseError");
  EXPECT_TRUE(said("W-FAILURE-UNDECLARED", "UC-00002-1").empty());  // the shelf handles all it calls fails with
  for (const auto& f : model.findings()) EXPECT_NE(f.code, "W-FIELD-UNKNOWN") << f.message;
}

// @verifies VER-00285-1
TEST_F(TestFailurePromises, AnOutcomeIsTheEndOfTheFailureItNamesAndAFailureEndsInOneOutcome) {
  // what escapes a use case's scenario and an outcome names ends there (DS-467), its own outcome or its base's
  EXPECT_TRUE(said("W-FAILURE-UNDECLARED", "UC-00003-1").empty());
  EXPECT_EQ(said("W-FAILURE-UNDECLARED", "UC-00001-1").size(), 2u);  // the same escapes, and no outcome names them
  EXPECT_EQ(model.find("UC-00003-1::unreadable")->field("fails"), "LoadError");
  // a failure the workspace names nowhere; one failure ending in two outcomes
  const auto unknown = said("W-OUTCOME-FAILURE-UNKNOWN", "UC-00005-1::lost");
  ASSERT_EQ(unknown.size(), 1u);
  EXPECT_NE(unknown[0].find("Missing"), std::string::npos);
  EXPECT_EQ(said("W-OUTCOME-FAILURE-TWICE", "UC-00005-1's").size(), 1u);
  // a use case that redefines its base's outcome by name has one end for the failure, not two
  EXPECT_TRUE(said("W-OUTCOME-FAILURE-TWICE", "UC-00004-1's").empty());
  // Busy is named by a signature, and nothing fails with Missing: only Missing is unknown
  EXPECT_TRUE(said("W-OUTCOME-FAILURE-UNKNOWN", "UC-00005-1::late").empty());
}

}  // namespace
