#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/Report.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// Each step of the check on its own (DS-186): a workspace written here, run through that step and
/// only the steps it needs, and the finding that step owns.
std::vector<std::string> codesOf(const std::string& text, const std::string& step) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("a.ds", text);
  EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  drift::ds::check::Context context(model, metamodel);
  auto all = drift::ds::check::StepFactory::of(context);
  std::map<std::string, std::unique_ptr<drift::ds::check::IStep>> chosen;
  std::vector<std::string> pending{step};
  while (!pending.empty()) {  // the step and every step it needs, nothing else
    const std::string key = pending.back();
    pending.pop_back();
    if (chosen.count(key)) continue;
    for (const auto& need : all.at(key)->needs()) pending.push_back(need);
    chosen[key] = std::move(all.at(key));
  }
  drift::ds::check::Checker(context, chosen).run(binder.notes());
  std::vector<std::string> out;
  for (const auto& f : model.findings()) out.push_back(f.code);
  for (const auto& f : model.coverage()) out.push_back(f.code);  // what is not yet written, kept apart (DS-216)
  return out;
}

bool has(const std::vector<std::string>& codes, const std::string& code) {
  for (const auto& c : codes)
    if (c == code) return true;
  return false;
}

const char* const kShop =
    "package shop {\n"
    "  requirement REQ-00001-1 {\n"
    "    title: The shop shall sell\n"
    "  }\n"
    "  module till {\n"
    "    class Stock {\n"
    "      + take(item: string) -> none\n"
    "    }\n"
    "    class Till {\n"
    "      @requirement REQ-00001-1\n"
    "      - stock: Stock\n"
    "      + sell(item: string) -> none\n"
    "    }\n";

TEST(TestLinker, AReferenceBecomesARelationAndAnUnpinnedArtefactIsAnError) {
  const auto codes = codesOf(std::string(kShop) +
                                 "    class Refund {\n"
                                 "      @requirement REQ-00001\n"
                                 "    }\n"
                                 "  }\n"
                                 "}\n",
                             "linker");
  EXPECT_TRUE(has(codes, "E-REF-UNPINNED"));
}

TEST(TestDerivation, AnyLanguageMayBeSaidAndOnlyANameThatLooksLikeNoneIsAFinding) {
  EXPECT_TRUE(has(codesOf("package shop {\n  language: cobl\n}\n", "derivation"), "W-LANGUAGE-UNKNOWN"));
  EXPECT_FALSE(has(codesOf("package shop {\n  language: cobol\n}\n", "derivation"), "W-LANGUAGE-UNKNOWN"));
  EXPECT_FALSE(has(codesOf("package shop {\n  language: cpp\n}\n", "derivation"), "W-LANGUAGE-UNKNOWN"));
  // the rule itself (DS-584), now generated (LanguageChecks, DS-596): any well-formed name, a version after it; a short
  // name a letter off is another language
  const auto judged = [](const std::string& said) {
    return has(codesOf("package shop {\n  language: " + said + "\n}\n", "derivation"), "W-LANGUAGE-UNKNOWN");
  };
  for (const char* said : {"go", "erlang", "prolog", "c++", "objective-c", "python3", "cpp17", "d", "r", "elm", "brainfuck"})
    EXPECT_FALSE(judged(said)) << said;
  for (const char* said : {"pyhton", "typescipt", "jvaa", "rustt", "Python", "3d", "go, rust"}) EXPECT_TRUE(judged(said)) << said;
  // a box that holds its container's language is not judged: the package's misspelling is said once
  const auto held = codesOf("package shop {\n  language: cobl\n  module till {\n  }\n}\n", "derivation");
  EXPECT_EQ(std::count(held.begin(), held.end(), "W-LANGUAGE-UNKNOWN"), 1);
}

TEST(TestBehaviourTyping, AMessageGivenMoreArgumentsThanItsOperationTakesIsAnError) {
  const auto codes = codesOf(std::string(kShop) +
                                 "    sequence Till::sell {\n"
                                 "      self -> stock.take(item, item)\n"
                                 "    }\n"
                                 "  }\n"
                                 "}\n",
                             "behaviour");
  EXPECT_TRUE(has(codes, "E-MSG-ARITY"));
}

TEST(TestInterfaceContracts, AStateNothingLeadsToIsAFinding) {
  const auto codes = codesOf(std::string(kShop) +
                                 "    state Stock {\n"
                                 "      initial Full\n"
                                 "      Full -> Empty on take\n"
                                 "      Lost -> Full on take\n"
                                 "    }\n"
                                 "  }\n"
                                 "}\n",
                             "interfaces");
  EXPECT_TRUE(has(codes, "W-STATE-UNREACHABLE"));
}

TEST(TestUseCaseContracts, AUseCaseNoOperationRealisesIsAFinding) {
  const auto codes = codesOf(
      "package p {\n"
      "  usecase UC-00001-1 greet(name: string) -> int {\n"
      "    title: Greet by name\n"
      "  }\n"
      "}\n",
      "usecases");
  EXPECT_TRUE(has(codes, "W-USECASE-UNREALISED"));
}

TEST(TestDiagramCheck, APatternThatNamesNothingDeclaredIsAFinding) {
  const auto codes = codesOf(std::string(kShop) +
                                 "  }\n"
                                 "}\n"
                                 "diagram HLD_Nothing {\n"
                                 "  kind: component\n"
                                 "  include: shop@nowhere::*\n"
                                 "}\n",
                             "diagrams");
  EXPECT_TRUE(has(codes, "W-DIAGRAM-UNDECLARED"));
}

TEST(TestScenarioCheck, AScenarioNamedTwiceForOneBehaviourIsAFinding) {
  const auto codes = codesOf(std::string(kShop) +
                                 "    sequence Stock::take {\n"
                                 "      opt nothing left / empty {\n"
                                 "        return\n"
                                 "      }\n"
                                 "    }\n"
                                 "    sequence Stock::take / empty {\n"
                                 "    }\n"
                                 "  }\n"
                                 "}\n",
                             "scenarios");
  EXPECT_TRUE(has(codes, "W-SCENARIO-TWICE"));
}

TEST(TestFailureCheck, AFailureTheSignatureSaysAndNoPathReachesIsAFinding) {
  const auto codes = codesOf(
      "package shop {\n"
      "  module till {\n"
      "    class Stock {\n"
      "      + take(item: string) -> none fails Busy\n"
      "    }\n"
      "    sequence Stock::take {\n"
      "      return\n"
      "    }\n"
      "  }\n"
      "}\n",
      "failure-check");
  EXPECT_TRUE(has(codes, "W-FAILURE-UNREACHED"));
}

TEST(TestWalkthroughCheck, AStepThatShowsNoDiagramIsAFinding) {
  const auto codes = codesOf(std::string(kShop) +
                                 "  }\n"
                                 "}\n"
                                 "diagram WALK_A {\n"
                                 "  kind: walkthrough\n"
                                 "  step Somewhere {\n"
                                 "    show: CL_Gone\n"
                                 "    text: Nothing.\n"
                                 "  }\n"
                                 "}\n",
                             "walkthroughs");
  EXPECT_TRUE(has(codes, "W-WALK-UNDECLARED"));
}

TEST(TestStructureCheck, AFieldItsKindDoesNotDeclareIsAFinding) {
  EXPECT_TRUE(has(codesOf("package shop {\n  colour: red\n}\n", "structure"), "W-FIELD-UNKNOWN"));
}

TEST(TestDependencyCheck, ACallIntoAnotherBoxsInterfaceNeedsAUse) {
  const auto codes = codesOf(
      "package p {\n"
      "  interface engine {\n"
      "    operation check(text: string) -> string\n"
      "  }\n"
      "}\n"
      "package q {\n"
      "  module face {\n"
      "    function run(text: string) -> string\n"
      "    sequence run {\n"
      "      local e: p@engine\n"
      "      -> e.check(text) -> json\n"
      "      return json\n"
      "    }\n"
      "  }\n"
      "}\n",
      "dependencies");
  EXPECT_TRUE(has(codes, "W-CONSUMES-UNDECLARED"));
}

TEST(TestRuleCheck, ARuleThatAnswersToNoRequirementIsAFinding) {
  const auto codes = codesOf(std::string(kShop) +
                                 "  }\n"
                                 "  rule till-draws-nothing {\n"
                                 "    title: the till sells; it never draws\n"
                                 "    for class c in shop@till\n"
                                 "    never m in c, s behaviour-of m, s uses x, x in shop@render\n"
                                 "  }\n"
                                 "}\n",
                             "rules");
  EXPECT_TRUE(has(codes, "W-RULE-NO-REQUIREMENT"));
}

TEST(TestContext, AnIdentityIsReadAfterTheRenamesLinkingMade) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::bind::Binder binder(model, metamodel);
  drift::ds::check::Context context(model, metamodel);
  context.reset(binder.notes());
  context.renamed()["p@m::Old"] = "p@m::New";
  EXPECT_EQ(context.current("p@m::Old"), "p@m::New");
  EXPECT_EQ(context.current("p@m::Kept"), "p@m::Kept");
}

TEST(TestReport, ItCountsWhatTheModelDeclaresExpectsRelatesAndFails) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::model::Entity a;
  a.kind = drift::ds::model::Kind::Class;
  a.id = "p@m::A";
  model.declare(a);
  drift::ds::model::Entity b = a;
  b.id = "p@m::B";
  b.expected = true;
  model.declare(b);
  model.report({"E-X", drift::ds::model::Severity::error, "broken", {}});
  model.report({"W-Y", drift::ds::model::Severity::warning, "odd", {}});
  const auto report = drift::ds::check::Report::of(model, metamodel);
  EXPECT_EQ(report.entities, 1);
  EXPECT_EQ(report.expected, 1);
  EXPECT_EQ(report.errors, 1);
  EXPECT_EQ(report.findings.size(), 2u);
}

}  // namespace
