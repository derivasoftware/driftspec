#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "DesignRules.hpp"

namespace {

/// The principle of the evaluator's pieces, as a rule of ds's design (DS-380): the design of ds keeps every one, and the same
/// design with one deliberate violation written into it is told which rule it breaks.
class TestEvaluatorPrinciples : public ::testing::Test {
 protected:
  using Edit = drift::ds::test::DesignRules::Edit;
  static std::vector<std::string> broken(const std::vector<Edit>& edits) { return drift::ds::test::DesignRules::broken(edits); }
  static bool has(const std::vector<std::string>& rules, const std::string& rule) { return drift::ds::test::DesignRules::has(rules, rule); }

  const std::string onFacts = "driftspec@drift@ds::check::the-solver-reads-facts";
};

TEST_F(TestEvaluatorPrinciples, TheDesignOfDsKeepsTheSolverOnTheFacts) { EXPECT_FALSE(has(broken({}), onFacts)); }

TEST_F(TestEvaluatorPrinciples, ASolverThatReadsTheModelIsTold) {
  const std::vector<std::string> rules = broken({{"ds/check.ds", "    class Solver {", "      - refs model_: model::Model\n"}});
  EXPECT_TRUE(has(rules, onFacts));
}

}  // namespace
