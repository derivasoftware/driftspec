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
#include "drift/ds/query/Callers.hpp"
#include "drift/ds/query/Calls.hpp"

namespace {

/// What a function's behaviours call (DS-674), read from inih's design: in the order written, through a parameter or
/// not, declared or not, with the fragments each call is in.
class TestCalls : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/inih")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::vector<drift::ds::query::Call> of(const std::string& function) const {
    return drift::ds::query::Calls(model).of("inih@ini::" + function);
  }
};

TEST_F(TestCalls, AFunctionsBehaviourIsTheSequenceWhoseSubjectItIs) {
  const auto behaviours = drift::ds::query::Calls(model).behaviours("inih@ini::ini_parse");
  ASSERT_EQ(behaviours.size(), 1u);
  EXPECT_EQ(behaviours[0], "inih@ini::ini_parse::sequence");
  EXPECT_TRUE(drift::ds::query::Calls(model).behaviours("inih@ini::ini_rstrip").empty());  // no sequence written
}

TEST_F(TestCalls, CallsAreInTheOrderWrittenAndAReturnIsNone) {
  const auto calls = of("ini_parse");
  ASSERT_EQ(calls.size(), 3u);  // fopen, ini_parse_file, fclose; the two returns are no calls
  EXPECT_EQ(calls[0].written, "fopen");
  EXPECT_EQ(calls[1].written, "ini_parse_file");
  EXPECT_EQ(calls[2].written, "fclose");
}

TEST_F(TestCalls, ACallToWhatTheDesignDeclaresNamesIt) {
  const auto calls = of("ini_parse");
  EXPECT_EQ(calls[0].callee, "");  // fopen: the design declares none
  EXPECT_EQ(calls[1].callee, "inih@ini::ini_parse_file");
  EXPECT_TRUE(calls[1].through.empty());
}

TEST_F(TestCalls, ACallThroughAParameterSaysWhichAndReachesItsContract) {
  const drift::ds::query::Calls calls(model);
  bool handler = false, reader = false;
  for (const auto& call : of("ini_parse_stream")) {
    if (call.through == "handler") {
      handler = true;
      EXPECT_EQ(call.written, "handler.call");
      EXPECT_EQ(call.callee, "inih@ini::ini_handler::call");
      EXPECT_EQ(calls.boxOf(call), "inih@ini::ini_handler");  // an operation is drawn on its holder
    }
    reader = reader || (call.through == "reader" && calls.boxOf(call) == "inih@ini::ini_reader");
  }
  EXPECT_TRUE(handler);
  EXPECT_TRUE(reader);
}

TEST_F(TestCalls, EachCallKnowsTheFragmentsItIsIn) {
  std::vector<std::string> pair;
  for (const auto& call : of("ini_parse_stream"))
    if (call.written == "ini_strncpy0" && !call.fragments.empty() && call.fragments.back() == "[pair]") pair = call.fragments;
  // the whole path, outermost first: the loop, the else of the comment line, the else of the continuation, the pair
  const std::vector<std::string> expected{"loop each line the reader gives", "[else]", "[else]", "[pair]"};
  EXPECT_EQ(pair, expected);
  const auto file = of("ini_parse_file");
  ASSERT_FALSE(file.empty());
  EXPECT_TRUE(file[0].fragments.empty());  // outside any fragment
}

TEST_F(TestCalls, AFirstBranchWithoutAScenarioReadsAsItsCondition) {
  bool continuation = false;
  for (const auto& call : of("ini_parse_stream"))
    continuation = continuation || (call.through == "handler" && call.fragments.size() == 3 && call.fragments[2] == "[continuation]");
  EXPECT_TRUE(continuation);
  // the comment-line alt's first branch has no scenario: what is under its else reads as else
  bool elseRead = false;
  for (const auto& call : of("ini_parse_stream"))
    for (const auto& f : call.fragments) elseRead = elseRead || f == "[else]";
  EXPECT_TRUE(elseRead);
}

TEST_F(TestCalls, ACallHandsInTheDeclaredFunctionsItsArgumentsName) {
  bool handed = false;
  for (const auto& call : of("ini_parse_string_length"))
    for (const auto& h : call.handed) handed = handed || (h.function == "inih@ini::ini_reader_string" && h.parameter == "reader");
  EXPECT_TRUE(handed);
  for (const auto& call : of("ini_parse_file")) EXPECT_TRUE(call.handed.empty());  // fgets is declared nowhere
}

TEST_F(TestCalls, OneModelHasOneCallsAndOneCallersKeptUntilItChanges) {
  // every diagram drawn from one model reads the same calls, walked once per subject (DS-926)
  const drift::ds::query::Calls& calls = drift::ds::query::Calls::over(model);
  EXPECT_EQ(&calls, &drift::ds::query::Calls::over(model));
  EXPECT_EQ(&calls.of("inih@ini::ini_parse"), &calls.of("inih@ini::ini_parse"));  // walked once, read in place
  EXPECT_EQ(calls.of("inih@ini::ini_parse").size(), drift::ds::query::Calls(model).of("inih@ini::ini_parse").size());
  const drift::ds::query::Callers& callers = drift::ds::query::Callers::over(model);
  EXPECT_EQ(&callers, &drift::ds::query::Callers::over(model));
  EXPECT_NE(model.derived("query::Calls"), nullptr);
  EXPECT_NE(model.derived("query::Callers"), nullptr);
  model.annotate("inih@ini::ini_parse", "note", "changed");  // the model changes: what was read of it goes
  EXPECT_EQ(model.derived("query::Calls"), nullptr);
  EXPECT_EQ(model.derived("query::Callers"), nullptr);
}

}  // namespace
