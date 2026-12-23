// @verifies VER-00037-9
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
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
#include "drift/ds/render/IrExport.hpp"

namespace {

/// A behaviour says what it gives back and a call which scenario it enters, over tests/corpus/scenarios.
class TestScenarios : public ::testing::Test {
 protected:
  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/scenarios")) {
      syntaxErrors += f.hasSyntaxErrors ? 1 : 0;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    for (const auto& f : model.findings()) lines[f.code].push_back(f.message);
  }

  bool reported(const std::string& code, const std::string& text) const {
    const auto found = lines.find(code);
    if (found == lines.end()) return false;
    for (const auto& line : found->second) {
      if (line.find(text) != std::string::npos) return true;
    }
    return false;
  }

  std::vector<std::string> labels(const std::string& diagram) {
    const auto ir = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + diagram));
    std::vector<std::string> out;
    for (const auto& edge : ir["edges"]) out.push_back(edge["label"].get<std::string>());
    return out;
  }

  static bool has(const std::vector<std::string>& labels, const std::string& label) {
    for (const auto& l : labels) {
      if (l == label) return true;
    }
    return false;
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  std::map<std::string, std::vector<std::string>> lines;
  int syntaxErrors = 0;
};

// @verifies VER-00030-2
TEST_F(TestScenarios, ACallThatNamesAScenarioExpandsToThatOne) {
  EXPECT_EQ(syntaxErrors, 0);
  const auto* message = model.find("bank@desk::Teller::serve::sequence/refused::m0");
  ASSERT_NE(message, nullptr);
  EXPECT_EQ(message->fields.at("expands"), "bank@core::Vault::withdraw::sequence/refused");
}

// @verifies VER-00030-2
TEST_F(TestScenarios, ACallThatNamesNoScenarioExpandsToTheDefault) {
  const auto* message = model.find("bank@desk::Teller::serve::sequence::m0");
  ASSERT_NE(message, nullptr);
  EXPECT_EQ(message->fields.at("expands"), "bank@core::Vault::withdraw::sequence");
}

// @verifies VER-00030-2
TEST_F(TestScenarios, AScenarioNobodyDeclaresIsAFinding) {
  EXPECT_TRUE(reported("W-SCENARIO-UNDECLARED", "no scenario 'stolen'"));
  EXPECT_EQ(lines["W-SCENARIO-UNDECLARED"].size(), 1U);
}

// @verifies VER-00063-1
TEST_F(TestScenarios, AReturnIsCheckedAgainstWhatTheOperationDeclares) {
  EXPECT_TRUE(reported("W-RETURN-TYPE", "Teller::receipt returns Receipt"));      // a literal where a designed class is promised
  EXPECT_TRUE(reported("W-RETURN-TYPE", "Teller::vaultOf returns core::Vault"));  // a designed class that is not the one promised
  EXPECT_EQ(lines["W-RETURN-TYPE"].size(), 2U);  // void, int and std::string are the code's words: never compared (DS-18)
}

// @verifies VER-00063-1
TEST_F(TestScenarios, AReturnThatAgreesIsNotAFinding) {
  EXPECT_FALSE(reported("W-RETURN-TYPE", "Teller::name"));
  EXPECT_FALSE(reported("W-RETURN-TYPE", "Teller::ready"));
  EXPECT_FALSE(reported("W-RETURN-TYPE", "Teller::serve"));
}

TEST_F(TestScenarios, ASubjectAloneDrawsItsDefaultScenario) {
  const auto drawn = labels("SEQ_Default");
  EXPECT_TRUE(has(drawn, "withdraw(amount)"));
  EXPECT_TRUE(has(drawn, "audit()"));
  EXPECT_FALSE(has(drawn, "withdraw(amount) / refused"));
}

TEST_F(TestScenarios, AScenarioIsSelectedAsItIsWrittenAndItsTraceFollowsIt) {
  const auto drawn = labels("SEQ_Refused");
  EXPECT_TRUE(has(drawn, "withdraw(amount) / refused"));
  EXPECT_FALSE(has(drawn, "audit()"));  // the default of withdraw is not what this trace enters
}

TEST_F(TestScenarios, AStarSelectsEveryScenario) {
  const auto drawn = labels("SEQ_All");
  EXPECT_TRUE(has(drawn, "withdraw(amount)"));
  EXPECT_TRUE(has(drawn, "withdraw(amount) / refused"));
  EXPECT_TRUE(has(drawn, "withdraw(amount) / stolen"));
}

TEST_F(TestScenarios, TheArrowBackCarriesWhatTheBehaviourReturns) {
  EXPECT_TRUE(has(labels("SEQ_Default"), "code"));
  EXPECT_FALSE(has(labels("SEQ_Default"), "int"));
}

}  // namespace
