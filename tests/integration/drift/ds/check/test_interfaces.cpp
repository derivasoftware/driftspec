// @verifies VER-00065-1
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

/// The external interfaces of a process and how they go down, over tests/corpus/interfaces.
class TestInterfaces : public ::testing::Test {
 protected:
  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/interfaces")) {
      syntaxErrors += f.hasSyntaxErrors ? 1 : 0;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    for (const auto& f : model.findings()) lines[f.code].push_back(f.message);
    for (const auto& f : model.coverage()) lines[f.code].push_back(f.message);  // kept apart (DS-216)
  }

  bool reported(const std::string& code, const std::string& text) const {
    const auto found = lines.find(code);
    if (found == lines.end()) return false;
    for (const auto& line : found->second) {
      if (line.find(text) != std::string::npos) return true;
    }
    return false;
  }

  bool related(const std::string& kind, const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().all()) {
      if (r.kind == kind && r.from == from && r.to == to) return true;
    }
    return false;
  }

  nlohmann::json diagram(const std::string& name) {
    return nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + name));
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  std::map<std::string, std::vector<std::string>> lines;
  int syntaxErrors = 0;
};

// @verifies VER-00064-1
TEST_F(TestInterfaces, AnInterfaceHoldsItsTypedOperationsAndTheirFields) {
  EXPECT_EQ(syntaxErrors, 0);
  const auto* op = model.find("shop@shell::buy");
  ASSERT_NE(op, nullptr);
  EXPECT_EQ(op->kind, drift::ds::model::Kind::Operation);
  EXPECT_EQ(op->fields.at("params"), "sku: string");
  EXPECT_EQ(op->fields.at("returns"), "int");
  EXPECT_EQ(op->fields.at("command"), "shop buy <sku>");
  EXPECT_EQ(op->fields.at("exit 2"), "refused");
}

// @verifies VER-00064-1
TEST_F(TestInterfaces, RequirementsAndConstraintsLinkToAnInterfaceOrAnOperation) {
  EXPECT_TRUE(related("satisfies", "shop@shell", "SREQ-00002-1"));
  EXPECT_TRUE(related("satisfies", "shop@shell::buy", "SREQ-00001-1"));
}

TEST_F(TestInterfaces, AnOperationIsTheSubjectOfItsSequenceAndItsTraceGoesDown) {
  const auto* message = model.find("shop@shell::buy::sequence/refused::m0");
  ASSERT_NE(message, nullptr);
  EXPECT_EQ(message->fields.at("expands"), "shop@till::main::sequence/refused");
  EXPECT_TRUE(related("behaviour-of", "shop@shell::buy::sequence", "shop@shell::buy"));
}

TEST_F(TestInterfaces, AnOperationWithNoSequenceIsAFinding) {
  EXPECT_TRUE(reported("W-OPERATION-NO-BEHAVIOUR", "shop@shell::forgotten"));
  EXPECT_EQ(lines["W-OPERATION-NO-BEHAVIOUR"].size(), 1U);
}

TEST_F(TestInterfaces, AnOutcomeThatNamesNoScenarioIsAFinding) {
  EXPECT_TRUE(reported("W-SCENARIO-UNDECLARED", "exits 3 on 'stolen'"));
  EXPECT_EQ(lines["W-SCENARIO-UNDECLARED"].size(), 1U);
}

TEST_F(TestInterfaces, AnOutcomeIsCheckedAgainstTheValueItsTraceEndsIn) {
  EXPECT_TRUE(reported("W-OUTCOME-MISMATCH", "promises exit 7 on 'default', and that trace ends in 0"));
  EXPECT_FALSE(reported("W-OUTCOME-MISMATCH", "exit 2"));  // refused ends in 2, two calls down
  EXPECT_EQ(lines["W-OUTCOME-MISMATCH"].size(), 1U);
}

// @verifies VER-00066-1
TEST_F(TestInterfaces, AViewIsAStateWithItsTextAndWhatBindsIt) {
  const auto* home = model.find("shop@web::state::Home");
  ASSERT_NE(home, nullptr);
  EXPECT_EQ(home->kind, drift::ds::model::Kind::View);
  EXPECT_NE(home->fields.at("text").find("A field for the code"), std::string::npos);
  EXPECT_TRUE(related("satisfies", home->id, "SREQ-00001-1"));
  EXPECT_TRUE(related("constrained-by", home->id, "CST-00001-1"));
}

// @verifies VER-00066-1
TEST_F(TestInterfaces, AnEventThatNamesAnOperationGoesDownAndAnyOtherIsALabel) {
  EXPECT_TRUE(related("on", "shop@web::state", "shop@web::buy"));
  EXPECT_EQ(lines.count("W-EVENT-UNDECLARED"), 0U);
}

// @verifies VER-00066-1
TEST_F(TestInterfaces, TheNavigationReportsViewsWithNoWayInOrOut) {
  EXPECT_TRUE(reported("W-VIEW-UNREACHABLE", "the view Lost"));
  EXPECT_TRUE(reported("W-VIEW-NO-WAY-OUT", "the view End"));
  EXPECT_TRUE(reported("W-VIEW-UNDECLARED", "'Ghost'"));
  EXPECT_EQ(lines["W-VIEW-UNREACHABLE"].size(), 1U);
  EXPECT_EQ(lines["W-VIEW-NO-WAY-OUT"].size(), 1U);
}

// @verifies VER-00064-1
TEST_F(TestInterfaces, AnInterfaceIsDrawnAsABoxWithItsOperations) {
  const auto ir = diagram("IF_Shell");
  ASSERT_EQ(ir["nodes"].size(), 1U);
  EXPECT_EQ(ir["nodes"][0]["id"], "shop@shell");
  EXPECT_EQ(ir["nodes"][0]["classifier"], "interface");
  EXPECT_NE(ir["nodes"][0].dump().find("buy(sku: string) -> int"), std::string::npos);
}

TEST_F(TestInterfaces, TheSequenceOfAnOperationIsDrawnDownThroughItsScenario) {
  const std::string drawn = diagram("SEQ_Buy").dump();
  EXPECT_NE(drawn.find("main(sku) / refused"), std::string::npos);
  EXPECT_NE(drawn.find("buy(sku: string)"), std::string::npos);
}

}  // namespace
