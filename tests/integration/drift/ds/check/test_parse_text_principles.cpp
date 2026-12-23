// @verifies VER-00193-2
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "DesignRules.hpp"

namespace {

/// The principles of parse and text, as rules of ds's design (DS-374): the design of ds keeps every one, and the same
/// design with one deliberate violation written into it is told which rule it breaks.
class TestParseTextPrinciples : public ::testing::Test {
 protected:
  using Edit = drift::ds::test::DesignRules::Edit;
  static std::vector<std::string> broken(const std::vector<Edit>& edits) { return drift::ds::test::DesignRules::broken(edits); }
  static bool has(const std::vector<std::string>& rules, const std::string& rule) { return drift::ds::test::DesignRules::has(rules, rule); }

  const std::string noModel = "driftspec@drift@ds::parse-knows-no-model";
  const std::string parseClasses = "driftspec@drift@ds::parse-operations-belong-to-classes";
  const std::string languageNoModel = "driftspec@drift@ds::parse-language-knows-no-model";
  const std::string languageClasses = "driftspec@drift@ds::parse-language-operations-belong-to-classes";
  const std::string textAlone = "driftspec@drift@ds::text-depends-on-no-engine-module";
  const std::string textStateless = "driftspec@drift@ds::text-holds-no-state";
};

// @verifies VER-00193-2
// @verifies VER-00194-2
// @verifies VER-00195-1
// @verifies VER-00196-1
TEST_F(TestParseTextPrinciples, TheDesignOfDsKeepsTheRulesOfParseAndText) {
  const std::vector<std::string> rules = broken({});
  for (const std::string& rule : {noModel, parseClasses, languageNoModel, languageClasses, textAlone, textStateless})
    EXPECT_FALSE(has(rules, rule)) << rule;
}

TEST_F(TestParseTextPrinciples, AClassOfParseThatKnowsTheModelIsTold) {
  const std::vector<std::string> rules =
      broken({{"driftcore:ds/parse.ds", "    class TreeReader {", "      - refs model_: driftspec@drift@ds::model::Model\n"}});
  EXPECT_TRUE(has(rules, noModel));
  EXPECT_FALSE(has(rules, parseClasses));
}

// @verifies VER-00194-2
TEST_F(TestParseTextPrinciples, AFunctionOfParseIsTold) {
  const std::vector<std::string> rules =
      broken({{"driftcore:ds/parse.ds", "  module parse {", "    function loose(text: std::string) -> std::string\n"}});
  EXPECT_TRUE(has(rules, parseClasses));
  EXPECT_FALSE(has(rules, noModel));
}

/// driftspec's own parse, its language, keeps the same two rules (DS-649).
TEST_F(TestParseTextPrinciples, ALanguageOfParseThatKnowsTheModelIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/parse.ds", "    class DriftSpecLanguage {", "      - refs model_: driftspec@drift@ds::model::Model\n"}});
  EXPECT_TRUE(has(rules, languageNoModel));
  EXPECT_FALSE(has(rules, languageClasses));
}

// @verifies VER-00194-2
TEST_F(TestParseTextPrinciples, AFunctionOfDriftSpecsOwnParseIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/parse.ds", "  module parse {", "    function loose(text: std::string) -> std::string\n"}});
  EXPECT_TRUE(has(rules, languageClasses));
  EXPECT_FALSE(has(rules, languageNoModel));
}

// @verifies VER-00195-1
TEST_F(TestParseTextPrinciples, AFunctionOfTextThatKnowsTheModelIsTold) {
  const std::vector<std::string> rules = broken(
      {{"driftcore:ds/text.ds", "  module text {", "    function describe(model: driftspec@drift@ds::model::Model) -> std::string\n"}});
  EXPECT_TRUE(has(rules, textAlone));
  EXPECT_FALSE(has(rules, textStateless));
}

// @verifies VER-00196-1
TEST_F(TestParseTextPrinciples, StateInTextIsTold) {
  const std::vector<std::string> rules =
      broken({{"driftcore:ds/text.ds", "  module text {", "    dataclass LastSplit {\n      + items: std::vector<std::string>\n    }\n"}});
  EXPECT_TRUE(has(rules, textStateless));
  EXPECT_FALSE(has(rules, textAlone));
}

}  // namespace
