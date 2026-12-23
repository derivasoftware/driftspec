// @verifies VER-00091-2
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

/// Use cases (REQ-00081-1, REQ-00082-2): a contract with its outcomes, realised by interface
/// operations, specialised by a specific one; over examples/hola, and over small workspaces that
/// break one rule each.
class TestUseCases : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("u.ds", text);
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  void loadExample() {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::vector<std::string> codes() const {
    std::vector<std::string> out;
    for (const auto& f : model.findings()) out.push_back(f.code);
    for (const auto& f : model.coverage()) out.push_back(f.code);  // kept apart (DS-216)
    return out;
  }

  bool has(const std::string& code) const {
    for (const auto& c : codes())
      if (c == code) return true;
    return false;
  }

  bool related(const std::string& kind, const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().all())
      if (r.kind == kind && r.from == from && r.to == to) return true;
    return false;
  }

  // a use case greet(name) with two outcomes; an interface operation realises it with what follows
  static std::string contract(const std::string& operation, const std::string& sequences, const std::string& extra = "") {
    return "package p {\n"
           "  usecase UC-00001-1 greet(name: string) -> int {\n"
           "    title: Greet by name\n"
           "    outcome default: a greeting\n"
           "    outcome empty-name: nobody is greeted\n"
           "  }\n" +
           extra +
           "  interface shell {\n"
           "    kind: cli\n" +
           operation + "  }\n" + sequences + "}\n";
  }
};

// @verifies VER-00090-1
TEST_F(TestUseCases, HolaRealisesItsUseCasesFromBothInterfacesAndChecksClean) {
  loadExample();
  EXPECT_TRUE(related("realises", "hola@shell::greet", "UC-00001-1"));
  EXPECT_TRUE(related("realises", "hola@web::greet", "UC-00002-1"));
  EXPECT_TRUE(related("inherits", "UC-00002-1", "UC-00001-1"));  // the specific specialises the generic
  EXPECT_TRUE(related("satisfies", "UC-00001-1", "SREQ-00001-1"));
  const drift::ds::model::Entity* outcome = model.find("UC-00001-1::empty-name");
  ASSERT_NE(outcome, nullptr);
  EXPECT_EQ(outcome->kind, drift::ds::model::Kind::Outcome);
  EXPECT_EQ(outcome->fields.at("returns"), "none");
  EXPECT_TRUE(model.findings().empty()) << codes().front();
}

TEST_F(TestUseCases, AnOperationThatHandlesEveryOutcomeKeepsTheContract) {
  load(contract("    operation greet(name: string) -> int : UC-00001-1\n",
                "  sequence shell::greet {\n    return 0\n  }\n  sequence shell::greet / empty-name {\n    return 2\n  }\n"));
  EXPECT_FALSE(has("W-USECASE-OUTCOME-UNHANDLED"));
  EXPECT_FALSE(has("W-USECASE-SIGNATURE"));
  EXPECT_FALSE(has("W-SCENARIO-NO-OUTCOME"));
}

TEST_F(TestUseCases, AnOperationThatGivesSomethingElseBreaksTheContract) {
  load(contract("    operation greet(name: string) -> string : UC-00001-1\n",
                "  sequence shell::greet {\n  }\n  sequence shell::greet / empty-name {\n  }\n"));
  EXPECT_TRUE(has("W-USECASE-SIGNATURE"));
}

// a use case that takes a container, realised by an operation that takes what follows (DS-1105)
static std::string takes(const std::string& parameter) {
  return "package p {\n"
         "  usecase UC-00001-1 count(names: std::vector<std::string>) -> int {\n"
         "    title: Count the names\n"
         "    outcome default: how many\n"
         "  }\n"
         "  interface shell {\n"
         "    kind: cli\n"
         "    operation count(names: " +
         parameter +
         ") -> int : UC-00001-1\n"
         "  }\n"
         "  sequence shell::count {\n    return 0\n  }\n"
         "}\n";
}

/// The whole written type is compared, not the name after its last ::, so a vector of strings is no set of strings
/// (DS-1105: both read "string>" before).
TEST_F(TestUseCases, AnOperationThatTakesAnotherContainerOfTheSameTypeBreaksTheContract) {
  load(takes("std::set<std::string>"));
  EXPECT_TRUE(has("W-USECASE-SIGNATURE"));
}

/// The qualifiers are not the type: std::vector<std::string> and vector<string> are one contract.
TEST_F(TestUseCases, AnOperationThatWritesTheSameTypeWithoutItsQualifiersKeepsTheContract) {
  load(takes("vector<string>"));
  EXPECT_FALSE(has("W-USECASE-SIGNATURE"));
}

TEST_F(TestUseCases, AnOutcomeNoScenarioHandlesIsReported) {
  load(contract("    operation greet(name: string) -> int : UC-00001-1\n", "  sequence shell::greet {\n    return 0\n  }\n"));
  EXPECT_TRUE(has("W-USECASE-OUTCOME-UNHANDLED"));  // empty-name has no scenario
}

TEST_F(TestUseCases, AScenarioNoOutcomeNamesIsReported) {
  load(contract("    operation greet(name: string) -> int : UC-00001-1\n",
                "  sequence shell::greet {\n    return 0\n  }\n  sequence shell::greet / empty-name {\n    return 2\n  }\n"
                "  sequence shell::greet / too-long {\n    return 3\n  }\n"));
  EXPECT_TRUE(has("W-SCENARIO-NO-OUTCOME"));
}

TEST_F(TestUseCases, AScenarioOfABranchThatNoOutcomeNamesIsReportedOnce) {
  load(contract("    operation greet(name: string) -> int : UC-00001-1\n",
                "  sequence shell::greet {\n    opt no name / empty-name {\n      return 2\n    }\n"
                "    opt odd / too-long {\n      return 3\n    }\n    opt odder / too-long {\n      return 3\n    }\n    return 0\n  }\n"));
  int said = 0;
  for (const auto& code : codes()) said += code == "W-SCENARIO-NO-OUTCOME" ? 1 : 0;
  EXPECT_EQ(said, 1);
  EXPECT_FALSE(has("W-USECASE-OUTCOME-UNHANDLED"));  // empty-name is handled, by its branch
}

// @verifies VER-00090-1
TEST_F(TestUseCases, ASpecificUseCaseInheritsTheOutcomesOfItsGeneric) {
  // UC-2 adds nothing of its own: an operation that realises it still owes empty-name
  load(contract("    operation greet(name: string) -> int : UC-00002-1\n", "  sequence shell::greet {\n    return 0\n  }\n",
                "  usecase UC-00002-1 greet(name: string) -> int : UC-00001-1 {\n    title: Greet from a page\n  }\n"));
  EXPECT_TRUE(has("W-USECASE-OUTCOME-UNHANDLED"));
  EXPECT_FALSE(has("W-USECASE-UNREALISED"));  // the generic is realised through the specific
}

TEST_F(TestUseCases, AUseCaseNothingRealisesAndAnUnknownOneAreReported) {
  load(contract("    operation greet(name: string) -> int : UC-00009-1\n", "  sequence shell::greet {\n    return 0\n  }\n"));
  EXPECT_TRUE(has("W-USECASE-UNDECLARED"));  // UC-00009-1 does not exist
  EXPECT_TRUE(has("W-USECASE-UNREALISED"));  // and nothing realises UC-00001-1
}

// @verifies VER-00090-1
TEST_F(TestUseCases, ADesignWithoutUseCasesOwesNone) {
  load(
      "package p {\n  interface shell {\n    kind: cli\n    operation greet(name: string) -> int\n  }\n"
      "  sequence shell::greet {\n    return 0\n  }\n}\n");
  for (const auto& code : codes()) EXPECT_EQ(code.find("USECASE"), std::string::npos) << code;
}

}  // namespace
