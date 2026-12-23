// @verifies VER-00105-4
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "Budget.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Evaluator.hpp"
#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The evaluation of structural rules over the model (REQ-00096-1): Datalog with stratified negation
/// over a finite model, so every rule is decided; a rule is broken by each binding that breaks it.
class TestRuleEvaluation : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("a.ds", text);
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::vector<std::string> messages(const std::string& code) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.message);
    return out;
  }
};

const char* const kBoxes =
    "package p {\n"
    "  requirement REQ-00001-1: The core shall not depend on render\n"
    "  module render {\n"
    "    class Canvas { }\n"
    "  }\n"
    "  module core {\n"
    "    class Model {\n"
    "      + canvas: p@render::Canvas\n"
    "      + draw() -> none {\n"
    "        @requirement REQ-00001-1\n"
    "      }\n"
    "      + size() -> int\n"
    "    }\n"
    "    class Clean { }\n"
    "    definition depends(a, b) {\n"
    "      if m in a, m owns b\n"
    "    }\n"
    "    definition traced(x) {\n"
    "      if x satisfies r\n"
    "    }\n";

TEST_F(TestRuleEvaluation, ARuleIsBrokenByEveryBindingThatBreaksIt) {
  load(std::string(kBoxes) +
       "    rule blind {\n"
       "      @requirement REQ-00001-1\n"
       "      for class c in p@core\n"
       "      never depends(c, x), x in p@render\n"
       "    }\n"
       "    rule owned {\n"
       "      @requirement REQ-00001-1\n"
       "      for class c in p@core\n"
       "      holds m in c\n"
       "    }\n"
       "    rule small {\n"
       "      @requirement REQ-00001-1\n"
       "      never c is class, c in p@render, m in c\n"
       "    }\n"
       "  }\n"
       "}\n");
  // never: the binding and the answer that breaks it, and the member the definition went through (DS-438)
  EXPECT_EQ(
      messages("E-RULE-BROKEN"),
      (std::vector<std::string>{"p@core::blind is broken for c = p@core::Model: x = p@render::Canvas (depends: m = p@core::Model::canvas)",
                                "p@core::owned is broken for c = p@core::Clean"}));  // holds: the binding with no answer
}

// @verifies VER-00107-1
TEST_F(TestRuleEvaluation, EveryBreachIsKeptWithItsBindingsItsAnswerAndWhereItLands) {
  load(std::string(kBoxes) +
       "    rule blind {\n"
       "      @requirement REQ-00001-1\n"
       "      for class c in p@core\n"
       "      never depends(c, x), x in p@render\n"
       "    }\n"
       "  }\n"
       "}\n");
  const auto& all = model.breaches();
  ASSERT_EQ(all.count("p@core::blind"), 1u);
  const auto& b = all.at("p@core::blind");
  ASSERT_EQ(b.size(), 1u);
  EXPECT_EQ(b[0].bindings, (std::vector<std::pair<std::string, std::string>>{{"c", "p@core::Model"}}));
  EXPECT_EQ(b[0].witness, (std::vector<std::pair<std::string, std::string>>{{"x", "p@render::Canvas"}}));
  EXPECT_EQ(b[0].location.line, 7);  // on the class that breaks it
}

TEST_F(TestRuleEvaluation, ANegationTestsWhatIsAlreadyBound) {
  load(std::string(kBoxes) +
       "    rule traced-methods {\n"
       "      @requirement REQ-00001-1\n"
       "      for method m in p@core\n"
       "      never not traced(m)\n"
       "    }\n"
       "  }\n"
       "}\n");
  EXPECT_EQ(messages("E-RULE-BROKEN"), (std::vector<std::string>{"p@core::traced-methods is broken for m = p@core::Model::size"}));
}

TEST_F(TestRuleEvaluation, ADefinitionRecursUntilItsFixpoint) {
  const std::string chain =
      "package p {\n"
      "  requirement REQ-00001-1: Ownership shall not loop\n"
      "  module m {\n"
      "    class A {\n"
      "      + b: p@m::B\n"
      "    }\n"
      "    class B {\n"
      "      + c: p@m::C\n"
      "    }\n"
      "    class C {\n"
      "      + %s\n"
      "    }\n"
      "    definition owns-through(a, b) {\n"
      "      if x in a, x owns b\n"
      "      if x in a, x owns c, owns-through(c, b)\n"
      "    }\n"
      "    rule no-loop {\n"
      "      @requirement REQ-00001-1\n"
      "      for class c in p@m\n"
      "      never owns-through(c, c)\n"
      "    }\n"
      "  }\n"
      "}\n";
  char text[1024];
  std::snprintf(text, sizeof text, chain.c_str(), "n: int");
  load(text);
  EXPECT_TRUE(messages("E-RULE-BROKEN").empty());
  model = drift::ds::model::Model(metamodel);
  std::snprintf(text, sizeof text, chain.c_str(), "a: p@m::A");  // C owns A: the loop closes three steps away
  load(text);
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 3u);
}

// DS-338: a definition applied with its second argument bound, or with none, answers what a full pass answered
TEST_F(TestRuleEvaluation, ADefinitionAnswersWhicheverOfItsArgumentsIsBound) {
  load(std::string(kBoxes) +
       "    rule reached {\n"
       "      @requirement REQ-00001-1\n"
       "      for class c in p@render\n"
       "      never depends(x, c)\n"
       "    }\n"
       "    rule any {\n"
       "      @requirement REQ-00001-1\n"
       "      never depends(a, b), b in p@render\n"
       "    }\n"
       "  }\n"
       "}\n");
  EXPECT_EQ(messages("E-RULE-BROKEN"),
            (std::vector<std::string>{
                "p@core::any is broken: a = p, b = p@render::Canvas (depends: m = p@core::Model::canvas)",  // the first witness in order
                "p@core::reached is broken for c = p@render::Canvas: x = p (depends: m = p@core::Model::canvas)"}));
}

// DS-338: a definition that applies another of its stratum is fixed after it, whatever their names say of the order:
// one pass, no recursion
TEST_F(TestRuleEvaluation, ADefinitionThatAppliesAnotherIsFixedAfterIt) {
  load(std::string(kBoxes) +
       "    definition aa-through(a, b) {\n"
       "      if depends(a, b)\n"
       "    }\n"
       "    rule blind-through {\n"
       "      @requirement REQ-00001-1\n"
       "      for class c in p@core\n"
       "      never aa-through(c, x), x in p@render\n"
       "    }\n"
       "  }\n"
       "}\n");
  EXPECT_EQ(messages("E-RULE-BROKEN"),
            (std::vector<std::string>{"p@core::blind-through is broken for c = p@core::Model: x = p@render::Canvas"}));
}

TEST_F(TestRuleEvaluation, WhatARuleNamesMustExistAndItsVariablesBeBound) {
  load(std::string(kBoxes) +
       "    rule wrong {\n"
       "      @requirement REQ-00001-1\n"
       "      for klass c in p@nowhere\n"
       "      holds c frobs y, depends(c), unknown(c), y != z, not traced(w)\n"
       "    }\n"
       "  }\n"
       "}\n");
  EXPECT_EQ(messages("E-RULE-UNKNOWN").size(), 4u);  // klass, p@nowhere, frobs, unknown
  EXPECT_EQ(messages("E-RULE-ARITY").size(), 1u);
  EXPECT_EQ(messages("E-RULE-UNSAFE").size(), 2u);  // z and w; y is bound by frobs as written
  EXPECT_TRUE(messages("E-RULE-BROKEN").empty());   // a rule with an error is not evaluated
}

const char* const kLink =
    "package p {\n"
    "  requirement REQ-00001-1: A message shall fit in a frame\n"
    "  module m {\n"
    "    class Link {\n"
    "      + send(msg: int, tag: string) -> bool {\n"
    "        rule in-range {\n"
    "          @requirement REQ-00001-1\n"
    "          for message k\n"
    "          where k calls p@m::Link::send, arg(k, msg, v)\n"
    "          holds v > 0, v < 100\n"
    "        }\n"
    "        rule tagged {\n"
    "          @requirement REQ-00001-1\n"
    "          for message k\n"
    "          where k calls p@m::Link::send, arg(k, tag, t)\n"
    "          never t = \"\"\n"
    "        }\n"
    "      }\n"
    "    }\n"
    "    class Client {\n"
    "      - refs link: Link\n"
    "      + run(n: int) -> none\n"
    "    }\n"
    "    sequence Client::run {\n"
    "      -> link.send(50, \"a\")\n"
    "      -> link.send(150, \"b\")\n"
    "      -> link.send(n, \"\")\n"
    "    }\n"
    "  }\n"
    "}\n";

// @verifies VER-00106-1
TEST_F(TestRuleEvaluation, ARuleOfAMemberIsKeptOrBrokenByTheLiteralsItsCallsPass) {
  load(kLink);
  std::vector<drift::core::finding::Finding> broken;
  for (const auto& f : model.findings())
    if (f.code == "E-RULE-BROKEN") broken.push_back(f);
  // 50 keeps in-range, 150 breaks it, n is a name: left out, undecided in the design;
  // the empty tag breaks tagged although its message passes a name for msg
  ASSERT_EQ(broken.size(), 2u);
  EXPECT_EQ(broken[0].message, "p@m::Link::send::in-range is broken for k = p@m::Client::run::sequence::m1, v = 150");
  EXPECT_EQ(broken[0].location.line, 26);  // on the call that breaks it, in its sequence
  EXPECT_EQ(broken[1].message, "p@m::Link::send::tagged is broken for k = p@m::Client::run::sequence::m2, t = \"\"");
}

// @verifies VER-00106-1
TEST_F(TestRuleEvaluation, ValuesCompareNumbersAsNumbersAndTheRestAsWritten) {
  load(
      "package p {\n"
      "  requirement REQ-00001-1: Values compare\n"
      "  module m {\n"
      "    class C { }\n"
      "    rule numbers {\n"
      "      @requirement REQ-00001-1\n"
      "      holds 10 > 9, 2.5 <= 2.50, 100 = 100.0, \"b\" != \"a\", \"x\" = \"x\"\n"
      "    }\n"
      "    rule text-has-no-order {\n"
      "      @requirement REQ-00001-1\n"
      "      holds \"b\" > \"a\"\n"
      "    }\n"
      "  }\n"
      "}\n");
  EXPECT_EQ(messages("E-RULE-BROKEN"), (std::vector<std::string>{"p@m::text-has-no-order is broken"}));
}

// DS-617: true and false are constants, the word a field holds. A bare true was a variable: it bound to
// anything, so `never c.flaky = true` broke over a class whose flaky is false, and restricted nothing.
// @verifies VER-00106-1
TEST_F(TestRuleEvaluation, TrueAndFalseAreConstantsAndCompareWithTheWordAFieldHolds) {
  load(
      "package p {\n"
      "  requirement REQ-00001-1: Nothing is flaky\n"
      "  module m {\n"
      "    class Steady {\n"
      "      flaky: false\n"
      "    }\n"
      "    class Shaky {\n"
      "      flaky: true\n"
      "    }\n"
      "    rule nothing-flaky {\n"
      "      @requirement REQ-00001-1\n"
      "      for class c in p@m\n"
      "      never c.flaky = true\n"
      "    }\n"
      "    rule steady-is-steady {\n"
      "      @requirement REQ-00001-1\n"
      "      for class c in p@m\n"
      "      where c = p@m::Steady\n"
      "      holds c.flaky = false\n"
      "    }\n"
      "  }\n"
      "}\n");
  EXPECT_EQ(messages("E-RULE-BROKEN"), (std::vector<std::string>{"p@m::nothing-flaky is broken for c = p@m::Shaky"}));
}

TEST_F(TestRuleEvaluation, ANegationThroughRecursionIsRejected) {
  load(std::string(kBoxes) +
       "    definition odd(a) {\n"
       "      if a is class, not odd(a)\n"
       "    }\n"
       "    rule uses-odd {\n"
       "      @requirement REQ-00001-1\n"
       "      for class c\n"
       "      never odd(c)\n"
       "    }\n"
       "  }\n"
       "}\n");
  EXPECT_EQ(messages("E-RULE-UNSTRATIFIED"),
            (std::vector<std::string>{"p@core::odd negates itself through recursion: no order of evaluation decides it"}));
  EXPECT_TRUE(messages("E-RULE-BROKEN").empty());
}

// DS-707 (CST-00015-1, REQ-00348-1, REQ-00349-1): two never rules whose ranges bind more than their claims answer from,
// so the evaluator answers them from the claim's side; what they report is what walking their ranges reported, word
// for word and in the same order. The second compares a field of a range's variable in its where: it waits for b to be
// bound by its range and binds nothing.
const char* const kClaimSide =
    "package p {\n"
    "  requirement REQ-00001-1: The core shall not hold render's classes, and nothing shall call a private method from outside its class\n"
    "  module render {\n"
    "    class B { }\n"
    "    class E { }\n"
    "  }\n"
    "  module core {\n"
    "    class A {\n"
    "      - b: p@render::B\n"
    "      + run() -> none\n"
    "    }\n"
    "    class C {\n"
    "      - make() -> none\n"
    "      + go() -> none\n"
    "    }\n"
    "    class D {\n"
    "      + start() -> none\n"
    "    }\n"
    "    sequence D::start {\n"
    "      local c: C\n"
    "      -> c.make()\n"
    "    }\n"
    "    rule core-holds-no-render-class {\n"
    "      title: no class of core holds a class of render\n"
    "      @requirement REQ-00001-1\n"
    "      for class c in p@core, class x in p@render\n"
    "      never m in c, m owns x\n"
    "    }\n"
    "    rule private-methods-are-called-from-their-class {\n"
    "      title: a private method is called only from its own class\n"
    "      @requirement REQ-00001-1\n"
    "      for class c in p, method b in p\n"
    "      where b.visibility = \"-\", not b in c\n"
    "      never m in c, s behaviour-of m, y in s, y calls b\n"
    "    }\n"
    "  }\n"
    "}\n";

// @verifies VER-00412-2
TEST_F(TestRuleEvaluation, ANeverAnsweredFromItsClaimsSideReportsWhatWalkingItsRangesReported) {
  load(kClaimSide);
  EXPECT_EQ(
      messages("E-RULE-BROKEN"),
      (std::vector<std::string>{"p@core::core-holds-no-render-class is broken for c = p@core::A, x = p@render::B: m = p@core::A::b",
                                "p@core::private-methods-are-called-from-their-class is broken for b = p@core::C::make, c = p@core::D: m = "
                                "p@core::D::start, s = p@core::D::start::sequence, y = p@core::D::start::sequence::m0"}));
}

// @verifies VER-00411-1
TEST_F(TestRuleEvaluation, AFieldComparedInAWhereWaitsForItsVariableAndBindsNothing) {
  load(kClaimSide);
  // b.visibility = "-" keeps the private methods its range binds; were the comparison to bind b, b would be the text
  // "-", which no call reaches, and the rule would say nothing
  const auto broken = messages("E-RULE-BROKEN");
  ASSERT_EQ(broken.size(), 2u);
  EXPECT_NE(broken[1].find("b = p@core::C::make"), std::string::npos);
}

// The budgets in instructions of a Release build (DDEV-1655, CST-00001-4): half again what each executed on a
// development machine (i5-10600K), a margin for another processor's library routines; the walks each one
// replaced took about ten times as long.
constexpr std::uint64_t kNeverOverEveryPairBudget = 50'000'000;                 // measured 33.8 million
constexpr std::uint64_t kSmallBoxBeforeAWideRelationBudget = 170'000'000;       // measured 113.3 million
constexpr std::uint64_t kDefinitionFromItsCheapestLiteralBudget = 115'000'000;  // measured 74.6 million
constexpr std::uint64_t kEachTupleOnceBudget = 120'000'000;                     // measured 81.0 million
constexpr std::uint64_t kManyTuplesBudget = 410'000'000;                        // measured 274.2 million (542.4 before DS-885)

// REQ-00348-1: a never rule ranging over every pair of 600 classes (360,000 bindings) whose claim answers from five
// inherits facts is answered from its claim's side: decided within its budget of instructions (CST-00001-4), where
// walking its ranges took about ten times as long (330 ms against 30, DS-707).
// @verifies VER-00409-2
TEST_F(TestRuleEvaluation, ANeverOverEveryPairOfAWideRangeIsAnsweredFromItsFewClaimFacts) {
#ifdef DS_EVIDENCE_BUILD
  GTEST_SKIP() << "the evidence build counts no budget; cpp-test counts it";
#endif
  std::ostringstream ws;
  ws << "package p {\n  requirement REQ-00001-1: No class shall inherit another\n  module m {\n";
  for (int i = 0; i < 600; ++i) ws << "    class C" << i << (i < 5 ? " : C" + std::to_string(i + 1) : "") << " { }\n";
  ws << "    rule no-class-inherits-another {\n      title: no class inherits another\n      @requirement REQ-00001-1\n"
     << "      for class c in p, class x in p\n      never c inherits x\n    }\n  }\n}\n";
  const drift::ds::test::BudgetCount run = drift::ds::test::Budget::count([&] { load(ws.str()); });
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 5u);
  EXPECT_LT(run.seconds, drift::ds::test::Budget::kHangSeconds) << "hung: " << run.seconds << " s";
  if (const std::string why = drift::ds::test::Budget::whyNot(run); !why.empty()) GTEST_SKIP() << why;
  RecordProperty("instructions", std::to_string(run.instructions));
  EXPECT_LT(run.instructions, kNeverOverEveryPairBudget)
      << "a never rule over 360,000 bindings with 5 claim facts executed " << run.instructions << " instructions";
}

// 600 modules of three classes each, and 1,800 inherits facts in a package the rule does not range over (REQ-00718-1):
// each module is walked by what it holds. Taken as the dearest step, x in m gave way to the 1,800 pairs, once a module:
// 15 ms against 170 to 207 on the same machine (DS-766).
// @verifies VER-00718-1
TEST_F(TestRuleEvaluation, ASmallBoxIsWalkedBeforeAWideRelation) {
#ifdef DS_EVIDENCE_BUILD
  GTEST_SKIP() << "the evidence build counts no budget; cpp-test counts it";
#endif
  std::ostringstream ws;
  ws << "package p {\n  requirement REQ-00001-1: No class shall inherit another\n";
  for (int m = 0; m < 600; ++m) {
    ws << "  module m" << m << " {\n";
    for (int c = 0; c < 3; ++c) ws << "    class C" << c << (m < 5 && c == 0 ? " : C1" : "") << " { }\n";
    ws << "  }\n";
  }
  ws << "  module rules {\n    rule no-class-inherits {\n      title: no class inherits another\n      @requirement REQ-00001-1\n"
     << "      for module m in p, class y in p\n      never x in m, x inherits y\n    }\n  }\n}\n"
     << "package q {\n  module wide {\n";
  for (int c = 0; c < 1800; ++c) ws << "    class W" << c << (c > 0 ? " : W" + std::to_string(c - 1) : "") << " { }\n";
  ws << "  }\n}\n";
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds", ws.str()));
  const auto checker = drift::ds::check::CheckerFactory::make(model, metamodel);
  const drift::ds::test::BudgetCount run = drift::ds::test::Budget::count([&] { checker->run(binder.notes()); });
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 5u);
  EXPECT_LT(run.seconds, drift::ds::test::Budget::kHangSeconds) << "hung: " << run.seconds << " s";
  if (const std::string why = drift::ds::test::Budget::whyNot(run); !why.empty()) GTEST_SKIP() << why;
  RecordProperty("instructions", std::to_string(run.instructions));
  EXPECT_LT(run.instructions, kSmallBoxBeforeAWideRelationBudget)
      << "a rule over 600 small boxes and a wide relation executed " << run.instructions << " instructions";
}

// A definition over 1,200 inherits facts, whose case writes the walk of a box of 2,400 classes before a lookup (REQ-00721-1):
// solved as written, each fact walks the box; solved from its cheapest literal, each fact is one lookup.
// @verifies VER-00721-1
TEST_F(TestRuleEvaluation, ADefinitionIsSolvedFromItsCheapestLiteral) {
#ifdef DS_EVIDENCE_BUILD
  GTEST_SKIP() << "the evidence build counts no budget; cpp-test counts it";
#endif
  std::ostringstream ws;
  ws << "package p {\n  requirement REQ-00001-1: No class shall inherit a tiny one\n  module tiny {\n    class T { }\n  }\n  module wide "
        "{\n";
  for (int c = 0; c < 2400; ++c)
    ws << "    class W" << c << (c == 0 ? " : T" : c <= 1200 ? " : W" + std::to_string(c - 1) : "") << " { }\n";
  ws << "    definition kin(a, x) {\n      title: a and x share a box, and a inherits x\n"
     << "      if a inherits b, a in s, x in s, a inherits x\n    }\n"
     << "    rule no-tiny-kin {\n      title: no class inherits a tiny one\n      @requirement REQ-00001-1\n"
     << "      for class c in p\n      never kin(c, x), x in p@tiny\n    }\n  }\n}\n";
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds", ws.str()));
  const auto checker = drift::ds::check::CheckerFactory::make(model, metamodel);
  const drift::ds::test::BudgetCount run = drift::ds::test::Budget::count([&] { checker->run(binder.notes()); });
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u);
  EXPECT_LT(run.seconds, drift::ds::test::Budget::kHangSeconds) << "hung: " << run.seconds << " s";
  if (const std::string why = drift::ds::test::Budget::whyNot(run); !why.empty()) GTEST_SKIP() << why;
  RecordProperty("instructions", std::to_string(run.instructions));
  EXPECT_LT(run.instructions, kDefinitionFromItsCheapestLiteralBudget)
      << "a definition over 1,200 facts and a wide box executed " << run.instructions << " instructions";
}

// What a definition holds is the same however its case is written (CST-00722-1).
// @verifies VER-00722-1
TEST_F(TestRuleEvaluation, ADefinitionHoldsTheSameWhateverOrderItsCaseIsWrittenIn) {
  const std::vector<std::string> cases = {"m in a, m owns b, b in p@render", "b in p@render, m owns b, m in a",
                                          "m owns b, b in p@render, m in a"};
  std::vector<std::vector<std::string>> told;
  for (const std::string& body : cases) {
    drift::ds::model::Model fresh{metamodel};
    model = std::move(fresh);
    load(std::string(kBoxes) + "    definition draws(a, b) {\n      if " + body + "\n    }\n" +
         "    rule core-draws-nothing {\n      @requirement REQ-00001-1\n      for class c in p@core\n      never draws(c, x)\n    }\n  "
         "}\n}\n");
    told.push_back(messages("E-RULE-BROKEN"));
  }
  ASSERT_FALSE(told[0].empty());
  EXPECT_EQ(told[1], told[0]);
  EXPECT_EQ(told[2], told[0]);
}

// A definition that compares a field waits for the variable it reads, whichever side it is written on (CST-00722-1,
// REQ-00349-1): solved as written, the comparison went first, bound b to the text "draft", and the definition held nothing.
// @verifies VER-00722-1
TEST_F(TestRuleEvaluation, ADefinitionThatComparesAFieldHoldsTheSameWhateverOrderItsCaseIsWrittenIn) {
  for (const std::string body : {"a satisfies b, b.status = \"draft\"", "b.status = \"draft\", a satisfies b"}) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1 {\n    status: draft\n    title: A thing shall be\n  }\n"
        "  module m {\n    class A {\n      @requirement REQ-00001-1\n    }\n"
        "    definition bad(a, b) {\n      title: a satisfies a draft b\n      if " +
        body +
        "\n    }\n"
        "    rule none {\n      title: no class satisfies a draft\n      @requirement REQ-00001-1\n"
        "      for class c in p\n      never bad(c, x)\n    }\n  }\n}\n");
    EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u) << body;
  }
}

// A comparison of a field reads what its variable is bound to and binds nothing (REQ-00349-1): a variable that only such
// comparisons and negations name is unsafe, and said so, not left to hold nothing in silence (DS-776).
// @verifies VER-00723-1
TEST_F(TestRuleEvaluation, AVariableOnlyFieldComparisonsNameIsUnsafe) {
  const auto unsafe = [this](const std::string& body) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1 {\n    status: draft\n    title: A thing shall be\n  }\n"
        "  module m {\n    class A {\n      @requirement REQ-00001-1\n    }\n"
        "    definition bad(a, b) {\n      title: a bad b\n      if " +
        body +
        "\n    }\n"
        "    rule none {\n      title: none\n      @requirement REQ-00001-1\n"
        "      for class c in p\n      never bad(c, x)\n    }\n  }\n}\n");
    const std::size_t said = messages("E-RULE-UNSAFE").size();
    EXPECT_LE(said, 1u) << body;  // the variable is said once, not again as a parameter
    return said > 0;
  };
  EXPECT_TRUE(unsafe("a is class, b.status = \"draft\""));
  EXPECT_TRUE(unsafe("b.status = \"draft\", a is class"));
  EXPECT_TRUE(unsafe("a is class, a.name = b.name, b.status != \"draft\""));
  EXPECT_TRUE(unsafe("a is class, a.name = b.name, not b in p@m"));
  EXPECT_FALSE(unsafe("a satisfies b, b.status = \"draft\""));
  EXPECT_FALSE(unsafe("b.status = \"draft\", a satisfies b"));
  EXPECT_FALSE(unsafe("a satisfies r, b satisfies r, a.name = b.name"));
}

// A comparison of a field waits for its variable in every search (REQ-00349-1): written first, it bound x to the text "B",
// so a never lost its break and a holds told a class that keeps it.
// @verifies VER-00724-1
TEST_F(TestRuleEvaluation, ARuleThatComparesAFieldAnswersAlikeWhateverOrderItIsWrittenIn) {
  const auto told = [this](const std::string& claim) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n    class B { }\n    class A : B { }\n"
        "    rule r {\n      title: a rule\n      @requirement REQ-00001-1\n      for class c in p\n      " +
        claim + "\n    }\n  }\n}\n");
    return messages("E-RULE-BROKEN");
  };
  for (const std::string kind : {"never", "holds"}) {
    const auto first = told(kind + " c inherits x, x.name = \"B\"");
    EXPECT_EQ(first.size(), 1u) << kind;
    EXPECT_EQ(told(kind + " x.name = \"B\", c inherits x"), first) << kind;
    EXPECT_EQ(told(kind + " \"B\" = x.name, c inherits x"), first) << kind;
  }
}

// What where reads a field of, where says what it is: a never's claim gives it no value (DS-776). Before, such a rule found
// its break in a large design and lost it in a small one. Written in the claim, it is found in both (DS-777).
// @verifies VER-00723-1
TEST_F(TestRuleEvaluation, AWhereSaysWhatItsVariablesAre) {
  const auto check = [this](const std::string& rule, int classes) {
    model = drift::ds::model::Model{metamodel};
    std::string text = "package p {\n  requirement REQ-00001-1 {\n    status: draft\n    title: A thing shall be\n  }\n  module m {\n";
    for (int c = 0; c < classes; ++c)
      text += "    class C" + std::to_string(c) + " {\n" + (c == 0 ? "      @requirement REQ-00001-1\n" : "") + "    }\n";
    load(text + "    rule r {\n      title: no class satisfies a draft\n      @requirement REQ-00001-1\n      for class c in p\n" + rule +
         "    }\n  }\n}\n");
  };
  for (const int classes : {3, 12}) {
    check("      where q.status = \"draft\"\n      never c satisfies q\n", classes);
    EXPECT_EQ(messages("E-RULE-UNSAFE").size(), 1u) << classes;  // said once, though where and the claim both name q
    for (const std::string rule : {"      never c satisfies q, q.status = \"draft\"\n", "      never q.status = \"draft\", c satisfies q\n",
                                   "      where q is requirement, q.status = \"draft\"\n      never c satisfies q\n"}) {
      check(rule, classes);
      EXPECT_TRUE(messages("E-RULE-UNSAFE").empty()) << rule;
      EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u) << rule << classes;
    }
  }
}

// A table reads fields as a rule does (REQ-00349-1, DS-776, DS-777): its where and its columns answer alike in either order,
// and a column that says nothing of what its variable is, is told and not drawn. Before, the first two lost their answer and
// the last filled every row with the text "A". A column of yes and no (holds) the same.
// @verifies VER-00725-1
TEST_F(TestRuleEvaluation, ATableThatComparesAFieldAnswersAlikeAndAnUnclearColumnIsUnsafe) {
  using Rows = std::vector<std::vector<std::string>>;
  const auto rows = [this](const std::string& where, const std::string& column) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1: A thing shall be\n  requirement REQ-00002-1: B thing shall be\n"
        "  module m {\n    class A {\n      @requirement REQ-00001-1\n    }\n    class B { }\n  }\n}\n\n"
        "diagram TB_T {\n  kind: table\n  for requirement q in p\n" +
        where + "  column id: q.id\n  column by: " + column + "\n}\n");
    Rows out;
    for (const auto& table : model.tables()) out.insert(out.end(), table.second.rows.begin(), table.second.rows.end());
    return out;
  };
  const Rows both = {{"REQ-00001-1", "A"}, {"REQ-00002-1", ""}};
  EXPECT_EQ(rows("", "y where y satisfies q, y.name = \"A\""), both);
  EXPECT_EQ(rows("", "y where y.name = \"A\", y satisfies q"), both);
  const Rows one = {{"REQ-00001-1", "A"}};
  EXPECT_EQ(rows("  where y satisfies q, y.name = \"A\"\n", "x where x satisfies q"), one);
  EXPECT_EQ(rows("  where y.name = \"A\", y satisfies q\n", "x where x satisfies q"), one);
  const Rows yesNo = {{"REQ-00001-1", "yes"}, {"REQ-00002-1", "no"}};
  EXPECT_EQ(rows("", "holds y satisfies q, y.name = \"A\""), yesNo);
  EXPECT_EQ(rows("", "holds y.name = \"A\", y satisfies q"), yesNo);
  EXPECT_TRUE(messages("E-RULE-UNSAFE").empty());
  EXPECT_TRUE(rows("", "holds y.name = \"A\"").empty());
  EXPECT_EQ(messages("E-RULE-UNSAFE").size(), 1u);
  EXPECT_TRUE(rows("  where y.name = \"A\"\n", "x where x satisfies q").empty());
  EXPECT_EQ(messages("E-RULE-UNSAFE").size(), 1u);
  EXPECT_TRUE(rows("", "y where y.name = \"A\"").empty());
  EXPECT_EQ(messages("E-RULE-UNSAFE").size(), 1u);
}

// A definition of 1,200 tuples, each reached through every one of 2,400 classes (REQ-00720-1): one way to each is enough.
// @verifies VER-00720-1
TEST_F(TestRuleEvaluation, EachTupleOfADefinitionIsFoundOnce) {
#ifdef DS_EVIDENCE_BUILD
  GTEST_SKIP() << "the evidence build counts no budget; cpp-test counts it";
#endif
  std::ostringstream ws;
  ws << "package p {\n  requirement REQ-00001-1: No tiny class shall have company\n  module wide {\n";
  for (int c = 0; c < 2400; ++c) ws << "    class W" << c << (c > 0 && c <= 1200 ? " : W" + std::to_string(c - 1) : "") << " { }\n";
  ws << "    definition company(a) {\n      title: a inherits, and shares its box with a class\n"
     << "      if a inherits b, a in s, x in s, x is class\n    }\n"
     << "    rule none-has-company {\n      title: no class has company\n      @requirement REQ-00001-1\n"
     << "      for class c in p\n      never company(c), c inherits y, name(y) = \"W0\"\n    }\n  }\n}\n";
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds", ws.str()));
  const auto checker = drift::ds::check::CheckerFactory::make(model, metamodel);
  const drift::ds::test::BudgetCount run = drift::ds::test::Budget::count([&] { checker->run(binder.notes()); });
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u);
  EXPECT_LT(run.seconds, drift::ds::test::Budget::kHangSeconds) << "hung: " << run.seconds << " s";
  if (const std::string why = drift::ds::test::Budget::whyNot(run); !why.empty()) GTEST_SKIP() << why;
  RecordProperty("instructions", std::to_string(run.instructions));
  EXPECT_LT(run.instructions, kEachTupleOnceBudget) << "a definition of 1,200 tuples executed " << run.instructions << " instructions";
}

// A definition of 90,000 tuples, every pair of 300 classes (REQ-00720-1): each answer is kept where it is told apart
// and derived from there, with no block made or copied per answer (DS-885); a set of vectors, a copy of each binding and
// a tuple made for each took about twice the instructions.
// @verifies VER-01440-1
TEST_F(TestRuleEvaluation, ADefinitionOfManyTuplesKeepsEachAnswerOnceWhereItIsToldApart) {
#ifdef DS_EVIDENCE_BUILD
  GTEST_SKIP() << "the evidence build counts no budget; cpp-test counts it";
#endif
  std::ostringstream ws;
  ws << "package p {\n  requirement REQ-00001-1: No class shall pair with a tiny one\n  module wide {\n";
  for (int c = 0; c < 300; ++c) ws << "    class W" << c << " { }\n";
  ws << "    definition pairs(a, b) {\n      title: a and b are classes of the wide module\n      if a in p@wide, b in p@wide\n    }\n"
     << "    rule no-pair-is-tiny {\n      title: no class pairs with a tiny one\n      @requirement REQ-00001-1\n"
     << "      for class c in p\n      never pairs(c, x), x in p@tiny\n    }\n  }\n"
     << "  module tiny {\n    class T { }\n  }\n}\n";
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds", ws.str()));
  const auto checker = drift::ds::check::CheckerFactory::make(model, metamodel);
  const drift::ds::test::BudgetCount run = drift::ds::test::Budget::count([&] { checker->run(binder.notes()); });
  EXPECT_TRUE(messages("E-RULE-BROKEN").empty());
  EXPECT_LT(run.seconds, drift::ds::test::Budget::kHangSeconds) << "hung: " << run.seconds << " s";
  if (const std::string why = drift::ds::test::Budget::whyNot(run); !why.empty()) GTEST_SKIP() << why;
  RecordProperty("instructions", std::to_string(run.instructions));
  EXPECT_LT(run.instructions, kManyTuplesBudget) << "a definition of 90,000 tuples executed " << run.instructions << " instructions";
}

// Finding each tuple once loses none (REQ-00720-1): tuples that share one name, one reached in several ways, and one
// reached only through the definition itself.
// @verifies VER-00720-1
TEST_F(TestRuleEvaluation, FindingEachTupleOnceLosesNone) {
  const std::string classes =
      "package p {\n  requirement REQ-00001-1: No class shall reach another\n  module m {\n"
      "    class D { }\n    class B : D { }\n    class C : D { }\n    class A : B, C { }\n"
      "    definition reaches(a, b) {\n      title: a inherits b, at any depth\n      if a inherits b\n"
      "      if a inherits x, reaches(x, b)\n    }\n";
  std::set<std::string> broken;
  for (const std::string from : {"A", "B", "C", "D"})
    for (const std::string to : {"A", "B", "C", "D"}) {
      model = drift::ds::model::Model{metamodel};
      load(classes +
           "    rule none {\n      title: none\n      @requirement REQ-00001-1\n      for class c in p\n      never reaches(c, x), name(c) "
           "= \"" +
           from + "\", name(x) = \"" + to + "\"\n    }\n  }\n}\n");
      if (!messages("E-RULE-BROKEN").empty()) broken.insert(from + to);
    }
  EXPECT_EQ(broken, (std::set<std::string>{"AB", "AC", "AD", "BD", "CD"}));
}

// A bare word is a variable, and a text read from a field or name(x) gives it no value (REQ-00750-1): a value left
// without quotes is told, where before it made the rule hold for everything.
// @verifies VER-00750-1
TEST_F(TestRuleEvaluation, AValueWithoutQuotesIsUnsafe) {
  const auto check = [this](const std::string& rule) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1 {\n    status: draft\n    title: A thing shall be\n  }\n"
        "  module m {\n    class A { }\n    class B : A { }\n"
        "    rule r {\n      title: a rule\n      @requirement REQ-00001-1\n" +
        rule + "    }\n  }\n}\n");
    return messages("E-RULE-UNSAFE").size();
  };
  EXPECT_EQ(check("      for requirement q in p\n      holds q.status = approved\n"), 1u);
  EXPECT_EQ(check("      for requirement q in p\n      holds approved = q.status\n"), 1u);
  EXPECT_EQ(check("      for class c in p\n      holds name(c) = Cart\n"), 1u);
  EXPECT_EQ(check("      for requirement q in p\n      where q.status = approved\n      holds x satisfies q\n"), 1u);
  // what stays right: a text in quotes, two fields, and an entity by its identity or another variable
  EXPECT_EQ(check("      for requirement q in p\n      holds q.status = \"approved\"\n"), 0u);
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u);
  EXPECT_EQ(check("      for class c in p\n      never c inherits x, name(x) = name(c)\n"), 0u);
  EXPECT_EQ(check("      for class c in p\n      never x = p@m::A, c inherits x\n"), 0u);
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u);
  EXPECT_EQ(check("      for class c in p\n      never c inherits x, y = x, name(y) = \"A\"\n"), 0u);
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u);
}

// A word used again is a variable that holds a text (REQ-00750-1): in two literals, across the where and the claim, and as a
// definition's parameter. Such rules find what they found before.
// @verifies VER-00750-1
TEST_F(TestRuleEvaluation, AVariableThatHoldsATextAndIsUsedTwiceIsKept) {
  const auto broken = [this](const std::string& rule) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n    class Cart { }\n    class Line { }\n  }\n"
        "  module n {\n    class Cart { }\n  }\n  module rules {\n"
        "    definition named(c, n) {\n      title: c has the name n\n      if c is class, n = name(c)\n    }\n"
        "    rule r {\n      title: a rule\n      @requirement REQ-00001-1\n      for class c in p\n" +
        rule + "    }\n  }\n}\n");
    EXPECT_TRUE(messages("E-RULE-UNSAFE").empty()) << rule;
    return messages("E-RULE-BROKEN").size();
  };
  EXPECT_EQ(broken("      never n = name(c), d is class, n = name(d), d != c\n"), 2u);
  EXPECT_EQ(broken("      where n = name(c)\n      never d is class, n = name(d), d != c\n"), 2u);
  EXPECT_EQ(broken("      never named(c, n), named(d, n), d != c\n"), 2u);
}

// An artefact's id in a rule is that artefact (REQ-00751-1), not a variable that any requirement answers.
// @verifies VER-00751-1
TEST_F(TestRuleEvaluation, ARequirementNamedInARuleIsThatRequirement) {
  load(
      "package p {\n  requirement REQ-00001-1: one\n  requirement REQ-00002-1: two\n"
      "  module m {\n    class A {\n      @requirement REQ-00002-1\n    }\n  }\n"
      "  rule nothing-keeps-one {\n    @requirement REQ-00001-1\n    for class c in p\n    never c satisfies REQ-00001-1\n  }\n"
      "  rule all-keep-one {\n    @requirement REQ-00001-1\n    for class c in p\n    holds c satisfies REQ-00001-1\n  }\n"
      "  rule all-keep-two {\n    @requirement REQ-00001-1\n    for class c in p\n    holds c satisfies REQ-00002-1\n  }\n}\n");
  EXPECT_EQ(messages("E-RULE-BROKEN"), (std::vector<std::string>{"p@all-keep-one is broken for c = p@m::A"}));
}

const char* const kTwoPackages =
    "package core {\n  module m {\n    class A : ui@v::B { }\n    class C : A { }\n  }\n}\n"
    "package ui {\n  module v {\n    class B { }\n  }\n}\n"
    "package rules {\n  requirement REQ-00001-1: A thing shall be\n  rule r {\n    @requirement REQ-00001-1\n";

// A package's name in a rule is that package (REQ-00751-1), not any box.
// @verifies VER-00751-1
TEST_F(TestRuleEvaluation, APackageNamedInARuleIsThatPackage) {
  load(std::string(kTwoPackages) + "    for class c in core\n    never c inherits x, x in ui\n  }\n}\n");
  ASSERT_EQ(messages("E-RULE-BROKEN").size(), 1u);
  EXPECT_NE(messages("E-RULE-BROKEN")[0].find("c = core@m::A"), std::string::npos);
  model = drift::ds::model::Model{metamodel};
  load(std::string(kTwoPackages) + "    for class c\n    holds c in core\n  }\n}\n");
  ASSERT_EQ(messages("E-RULE-BROKEN").size(), 1u);
  EXPECT_NE(messages("E-RULE-BROKEN")[0].find("c = ui@v::B"), std::string::npos);
}

// A variable of the for, and a word that two literals share, stay variables though a package has that name.
// @verifies VER-00751-1
TEST_F(TestRuleEvaluation, AVariableNamedAsAPackageStaysAVariable) {
  load(std::string(kTwoPackages) + "    for class ui in core\n    never ui inherits x, x in core\n  }\n}\n");
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u);  // C inherits A, both of core
  model = drift::ds::model::Model{metamodel};
  load(std::string(kTwoPackages) + "    for class c in core\n    never c inherits ui, ui in core\n  }\n}\n");
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u);
}

// Each case of a definition is alone: a package named once in each of two is that package in both (REQ-00751-1).
// @verifies VER-00751-1
TEST_F(TestRuleEvaluation, APackageNamedOnceInEachCaseIsThatPackage) {
  load(std::string(kTwoPackages) +
       "    for class c in core\n    never reaches-ui(c)\n  }\n  definition reaches-ui(c) {\n"
       "    title: c inherits of ui, or through another\n    if c inherits x, x in ui\n    if c inherits y, y inherits z, z in ui\n  "
       "}\n}\n");
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 2u);  // A, and C through A
  model = drift::ds::model::Model{metamodel};
  load(std::string(kTwoPackages) +
       "    for class c in ui\n    never reaches-core(c)\n  }\n  definition reaches-core(c) {\n"
       "    title: c is under core\n    if x inherits c, c in core\n    if c inherits y, y in core\n  }\n}\n");
  EXPECT_TRUE(messages("E-RULE-BROKEN").empty());  // B is of ui: read as a variable, core was any box and B was told
}

// What a rule reads must be able to be (REQ-00752-1): a misspelt field, value or kind made a rule that proves nothing.
// @verifies VER-00752-1
TEST_F(TestRuleEvaluation, AFieldOrAValueThatCannotBeIsTold) {
  const auto told = [this](const std::string& claim) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1 {\n    status: draft\n    title: A thing shall be\n  }\n"
        "  requirement REQ-00002-1 {\n    status: odd\n    title: B thing shall be\n  }\n  module m {\n    class A {\n      colour: red\n  "
        "  }\n  }\n"
        "  rule r {\n    @requirement REQ-00001-1\n    for requirement q in p\n    " +
        claim + "\n  }\n}\n");
    return messages("E-RULE-UNKNOWN").size();
  };
  EXPECT_EQ(told("never q.statu = \"draft\""), 1u);
  EXPECT_EQ(told("holds q.statu != \"draft\""), 1u);
  EXPECT_EQ(told("never q.status = \"drfat\""), 1u);
  EXPECT_EQ(told("never x satisfies q, kind(x) = \"metod\""), 1u);
  EXPECT_EQ(told("never q.status = \"draft\""), 0u);
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u);
  EXPECT_EQ(told("never q.status = \"\""), 0u);
  EXPECT_EQ(told("never q.status = \"odd\""), 0u);  // a value the design writes, though no status lists it
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 1u);
  EXPECT_EQ(told("never q.title = \"any text\""), 0u);
  EXPECT_EQ(told("never x satisfies q, kind(x) = \"method\""), 0u);
  EXPECT_EQ(told("never x satisfies q, x.colour = \"red\""), 0u);  // no kind declares it, but something writes it
}

// A field nobody writes yet is no error unless it looks like a misspelling of a field that exists
// (REQ-00752-1): it may come later. One letter off a declared field or a written one is told, naming that field.
// @verifies VER-00752-1
TEST_F(TestRuleEvaluation, AFieldNobodyWritesIsToldOnlyWhenItLooksLikeAMisspelling) {
  const auto told = [this](const std::string& claim) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1 {\n    status: draft\n    title: A thing shall be\n  }\n  module m {\n"
        "    class A {\n      colour: red\n    }\n  }\n"
        "  rule r {\n    @requirement REQ-00001-1\n    for requirement q in p\n    " +
        claim + "\n  }\n}\n");
    return messages("E-RULE-UNKNOWN");
  };
  EXPECT_TRUE(told("holds q.mentor != \"\"").empty());  // nobody writes a mentor yet, and it is no other field
  EXPECT_TRUE(told("never q.ab = \"x\"").empty());      // too short to be a misspelling of anything
  const auto statu = told("never q.statu = \"draft\"");
  ASSERT_EQ(statu.size(), 1u);
  EXPECT_NE(statu[0].find("'status'"), std::string::npos) << statu[0];
  const auto colur = told("never x satisfies q, x.colur = \"red\"");  // one letter off a field only the design writes
  ASSERT_EQ(colur.size(), 1u);
  EXPECT_NE(colur[0].find("'colour'"), std::string::npos) << colur[0];
}

// A table's verdict of a rule (REQ-00753-1): one that was not evaluated says so, where it read holds.
// @verifies VER-00753-1
TEST_F(TestRuleEvaluation, ATableSaysWhichRulesWereNotEvaluated) {
  const auto rule = [](const std::string& name, const std::string& body) {
    return "    rule " + name + " {\n      @requirement REQ-00001-1\n      for class c in p\n" + body + "    }\n";
  };
  load("package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n    class A { }\n    class B : A { }\n" +
       rule("a-kept", "      never c inherits c\n") + rule("b-broken", "      never c inherits x\n") +
       rule("c-unknown", "      never c inherit x\n") + rule("d-unsafe", "      never not c inherits x\n") + rule("e-noclaim", "") +
       rule("f-vacuous", "      never r inherits x, r is requirement\n") +
       rule("g-not-vacuous", "      never c inherits c, r is requirement, not r inherits c\n") +
       "    definition empty(c) {\n      if c is requirement, c inherits x\n    }\n"
       "    definition half(c) {\n      if c is requirement, c inherits x\n      if c inherits c\n    }\n"
       "    definition loop(c) {\n      if c is requirement, c inherits x\n      if loop(c)\n    }\n" +
       rule("h-empty", "      never empty(c)\n") + rule("i-half-empty", "      never half(c)\n") + rule("j-loop", "      never loop(c)\n") +
       "    definition through(c) {\n      if empty(c)\n    }\n" + rule("k-through", "      never through(c)\n") +
       rule("l-not-empty", "      never c inherits c, not empty(c)\n") +
       "  }\n}\n\ndiagram TB_R {\n  kind: table\n  for rule r in p\n  column rule: r.name\n  column model: r.holds\n}\n");
  ASSERT_EQ(model.tables().size(), 1u);
  std::vector<std::vector<std::string>> rows = model.tables().begin()->second.rows;
  EXPECT_EQ(rows, (std::vector<std::vector<std::string>>{{"a-kept", "holds"},
                                                         {"b-broken", "broken"},
                                                         {"c-unknown", "not evaluated"},
                                                         {"d-unsafe", "not evaluated"},
                                                         {"e-noclaim", "not evaluated"},
                                                         {"f-vacuous", "not evaluated"},
                                                         {"g-not-vacuous", "holds"},
                                                         {"h-empty", "not evaluated"},
                                                         {"i-half-empty", "holds"},
                                                         {"j-loop", "not evaluated"},
                                                         {"k-through", "not evaluated"},
                                                         {"l-not-empty", "holds"}}));
}

// x.id where ... in a column keeps the rows it finds nothing for (REQ-00754-1): its where filtered the whole table.
// @verifies VER-00754-1
TEST_F(TestRuleEvaluation, AColumnThatFindsNothingKeepsItsRow) {
  using Rows = std::vector<std::vector<std::string>>;
  const auto rows = [this](const std::string& table) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1: one\n  requirement REQ-00002-1: two\n  module m {\n"
        "    class A {\n      @requirement REQ-00001-1\n    }\n    class B {\n      @requirement REQ-00001-1\n    }\n  }\n}\n\n"
        "diagram TB_T {\n  kind: table\n  for requirement q in p\n" +
        table + "}\n");
    return model.tables().empty() ? Rows{} : model.tables().begin()->second.rows;
  };
  const Rows all = {{"REQ-00001-1", "p@m::A"}, {"REQ-00001-1", "p@m::B"}, {"REQ-00002-1", ""}};
  EXPECT_EQ(rows("  column id: q.id\n  column by: x.id where x satisfies q\n"), all);
  EXPECT_EQ(rows("  column id: q.id\n  column by: id(x) where x satisfies q\n"), all);
  EXPECT_EQ(rows("  where x satisfies q\n  column id: q.id\n  column by: x.id\n"), (Rows{all[0], all[1]}));  // the table's where
  // the same where on the line under the column filters the whole table, as before
  EXPECT_EQ(rows("  column id: q.id\n  column by: x.id\n  where x satisfies q\n"), (Rows{all[0], all[1]}));
  EXPECT_EQ(rows("  column by: q.title\n  column id: q.id where q.title = \"two\"\n"), (Rows{{"two", "REQ-00002-1"}}));
}

// The where a column says is still checked as the table's is (REQ-00754-1): the other columns know its x, a condition that
// matches nothing is told, and a broken definition leaves no table.
// @verifies VER-00754-1
TEST_F(TestRuleEvaluation, AColumnsWhereIsCheckedAsTheTablesIs) {
  using Rows = std::vector<std::vector<std::string>>;
  const auto rows = [this](const std::string& columns) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1: one\n  requirement REQ-00002-1: two\n  module m {\n"
        "    class A {\n      @requirement REQ-00001-1\n    }\n    class C : A { }\n"
        "    definition bad(c, q) {\n      title: broken\n      if c nothing-like-this q\n    }\n  }\n}\n\n"
        "diagram TB_T {\n  kind: table\n  for requirement q in p\n  column id: q.id\n" +
        columns + "}\n");
    return model.tables().empty() ? Rows{} : model.tables().begin()->second.rows;
  };
  EXPECT_EQ(rows("  column by: x.id where x satisfies q\n  column root: holds not x inherits x\n  column under: y where y inherits x\n"),
            (Rows{{"REQ-00001-1", "p@m::A", "yes", "C"}, {"REQ-00002-1", "", "", ""}}));
  EXPECT_TRUE(messages("E-RULE-UNSAFE").empty());
  rows("  column by: x.id where x is requirement, x inherits q\n");
  EXPECT_FALSE(messages("W-RULE-NEVER-MATCHES").empty());
  EXPECT_TRUE(rows("  column by: x.id where p@m::bad(x, q)\n").empty());
}

// A filter of the table that uses a column's x is solved with that column's where, as before (REQ-00754-1).
// @verifies VER-00754-1
TEST_F(TestRuleEvaluation, AFilterThatUsesAColumnsVariableKeepsItsWhere) {
  using Rows = std::vector<std::vector<std::string>>;
  const auto rows = [this](const std::string& table) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1: one\n  requirement REQ-00002-1: two\n  module m {\n"
        "    class A {\n      @requirement REQ-00001-1\n    }\n    class B {\n      @requirement REQ-00001-1\n    }\n  }\n}\n\n"
        "diagram TB_T {\n  kind: table\n  for requirement q in p\n" +
        table + "}\n");
    EXPECT_TRUE(messages("E-RULE-UNSAFE").empty()) << table;
    return model.tables().empty() ? Rows{} : model.tables().begin()->second.rows;
  };
  const std::string column = "  column id: q.id\n  column by: x.id where x satisfies q\n";
  EXPECT_EQ(rows("  where x.name != \"B\"\n" + column), (Rows{{"REQ-00001-1", "p@m::A"}}));
  EXPECT_EQ(rows("  where not x inherits x\n" + column), (Rows{{"REQ-00001-1", "p@m::A"}, {"REQ-00001-1", "p@m::B"}}));
  EXPECT_EQ(rows("  where q.title = \"two\"\n" + column), (Rows{{"REQ-00002-1", ""}}));  // a filter of the row alone
}

// A column whose where uses the x of another waits for it, in either order (REQ-00754-1): with no x it stays empty, and
// nothing is said of the row that is not so.
// @verifies VER-00754-1
TEST_F(TestRuleEvaluation, AColumnWaitsForTheOneThatFindsItsVariable) {
  using Rows = std::vector<std::vector<std::string>>;
  const auto rows = [this](const std::string& columns) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1: one\n  requirement REQ-00002-1: two\n  requirement REQ-00003-1: three\n  module m {\n"
        "    class A {\n      @requirement REQ-00001-1\n    }\n    class B : A {\n      @requirement REQ-00003-1\n    }\n  }\n}\n\n"
        "diagram TB_T {\n  kind: table\n  for requirement q in p\n  column id: q.id\n" +
        columns + "}\n");
    return model.tables().empty() ? Rows{} : model.tables().begin()->second.rows;
  };
  const std::string by = "  column by: x.id where x satisfies q\n", under = "  column under: y.id where y inherits x\n";
  EXPECT_EQ(rows(by + under), (Rows{{"REQ-00001-1", "p@m::A", "p@m::B"}, {"REQ-00002-1", "", ""}, {"REQ-00003-1", "p@m::B", ""}}));
  EXPECT_EQ(rows(under + by), (Rows{{"REQ-00001-1", "p@m::B", "p@m::A"}, {"REQ-00002-1", "", ""}, {"REQ-00003-1", "", "p@m::B"}}));
  // two that wait for each other are solved together, and drop the rows that find nothing
  EXPECT_EQ(rows("  column by: x.id where x satisfies q, y inherits x\n  column under: y.id where y inherits x\n"),
            (Rows{{"REQ-00001-1", "p@m::A", "p@m::B"}}));
}

// The where of a column is written once, though kept twice: a word in it counts once (REQ-00750-1, REQ-00751-1, REQ-00754-1).
// @verifies VER-00754-1
TEST_F(TestRuleEvaluation, AWordInAColumnsWhereCountsOnce) {
  using Rows = std::vector<std::vector<std::string>>;
  const auto rows = [this](const std::string& table) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1 {\n    status: draft\n    title: one\n  }\n  module m {\n"
        "    class A {\n      @requirement REQ-00001-1\n    }\n  }\n}\npackage ui {\n  module v {\n"
        "    class B {\n      @requirement REQ-00001-1\n    }\n  }\n}\n\n"
        "diagram TB_T {\n  kind: table\n  for requirement q in p\n  column id: q.id\n" +
        table + "}\n");
    return model.tables().empty() ? Rows{} : model.tables().begin()->second.rows;
  };
  EXPECT_TRUE(rows("  column by: x.id where x satisfies q, q.status = draft\n").empty());
  EXPECT_EQ(messages("E-RULE-UNSAFE").size(), 1u);
  EXPECT_EQ(rows("  column by: x.id where x satisfies q, x in ui\n"), (Rows{{"REQ-00001-1", "ui@v::B"}}));
  EXPECT_EQ(rows("  column by: x.id where x satisfies q\n  column own: q.title where x in ui\n"),
            (Rows{{"REQ-00001-1", "ui@v::B", "one"}}));
}

// An id in a rule is that artefact, after = and != too, and one nothing declares is told (REQ-00751-1): both were any
// requirement, so a typo gave a wrong answer.
// @verifies VER-00751-1
TEST_F(TestRuleEvaluation, AnIdIsThatArtefactOrIsTold) {
  const auto check = [this](const std::string& claim) {
    model = drift::ds::model::Model{metamodel};
    load(
        "package p {\n  requirement REQ-00001-1: one\n  requirement REQ-00002-1: two\n  module m {\n"
        "    class A {\n      @requirement REQ-00002-1\n      @requirement REQ-00009-1\n    }\n  }\n"
        "  rule r {\n    @requirement REQ-00001-1\n    for class c in p\n    " +
        claim + "\n  }\n}\n");
    return std::make_pair(messages("E-RULE-BROKEN").size(), messages("E-RULE-UNKNOWN").size());
  };
  using Told = std::pair<std::size_t, std::size_t>;  // broken, unknown
  EXPECT_EQ(check("never c satisfies q, q = REQ-00001-1"), Told(0, 0));
  EXPECT_EQ(check("never c satisfies q, q = REQ-00002-1"), Told(1, 0));
  EXPECT_EQ(check("never c satisfies q, q != REQ-00001-1, q is requirement"), Told(1, 0));
  EXPECT_EQ(check("never not c satisfies REQ-00001-1"), Told(1, 0));
  EXPECT_EQ(check("never c satisfies REQ-00008-1"), Told(0, 1));  // nothing says it
  EXPECT_EQ(check("holds c satisfies REQ-00009-1"), Told(0, 1));  // said by A, declared by nothing
  EXPECT_EQ(check("never c satisfies REQ-00002-2"), Told(0, 1));  // another revision
}

// What one case of a definition says of a variable says nothing of another case (REQ-00753-1).
// @verifies VER-00753-1
TEST_F(TestRuleEvaluation, ACaseIsNotToldForWhatAnotherSaysOfItsVariable) {
  load(
      "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n    class A { }\n    class B : A { }\n"
      "    definition half(c) {\n      title: either\n      if c is requirement, c inherits x\n      if c inherits y\n    }\n  }\n}\n");
  ASSERT_EQ(messages("W-RULE-NEVER-MATCHES").size(), 1u);
  EXPECT_NE(messages("W-RULE-NEVER-MATCHES")[0].find("c inherits x"), std::string::npos);
}

// A recursive definition holds all it reaches (REQ-00755-1), however it calls itself: checked against reach worked out apart.
// @verifies VER-00755-1
TEST_F(TestRuleEvaluation, ARecursiveDefinitionHoldsAllItReaches) {
  const std::vector<std::string> definitions = {
      "definition up(a, b) {\n      if a inherits b\n      if a inherits c, up(c, b)\n    }\n",    // one call
      "definition up(a, b) {\n      if a inherits b\n      if up(a, c), up(c, b)\n    }\n",        // two calls
      "definition up(a, b) {\n      if a inherits b\n      if a inherits c, other(c, b)\n    }\n"  // each other
      "    definition other(a, b) {\n      if a inherits b\n      if a inherits c, up(c, b)\n    }\n"};
  for (int seed = 1; seed <= 6; ++seed) {
    const int n = 9;
    std::vector<std::vector<bool>> reach(n, std::vector<bool>(n, false));
    std::string classes;
    unsigned x = static_cast<unsigned>(seed) * 2654435761u;
    for (int i = 0; i < n; ++i) {
      classes += "    class C" + std::to_string(i);
      std::string bases;
      for (int j = 0; j < i; ++j) {
        x = x * 1103515245u + 12345u;
        if ((x >> 16) % 3 != 0) continue;
        reach[i][j] = true;
        bases += (bases.empty() ? " : C" : ", C") + std::to_string(j);
      }
      classes += bases + " { }\n";
    }
    for (int k = 0; k < n; ++k)
      for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) reach[i][j] = reach[i][j] || (reach[i][k] && reach[k][j]);
    for (const std::string& definition : definitions) {
      model = drift::ds::model::Model{metamodel};
      load("package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n" + classes + "    " + definition +
           "  }\n}\n\n"
           "diagram TB_T {\n  kind: table\n  for class a in p, class b in p\n  where p@m::up(a, b)\n  column a: a.name\n  column b: "
           "b.name\n}\n");
      std::vector<std::vector<std::string>> expected;
      for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
          if (reach[i][j]) expected.push_back({"C" + std::to_string(i), "C" + std::to_string(j)});
      ASSERT_EQ(model.tables().size(), 1u);
      EXPECT_EQ(model.tables().begin()->second.rows, expected) << seed << definition;
    }
  }
}

// Twice the chain is four times the pairs it finds, and about four times the steps (REQ-00755-1): it was over eight times.
// @verifies VER-00755-1
TEST_F(TestRuleEvaluation, TheStepsOfARecursiveDefinitionGrowWithWhatItFinds) {
  const auto steps = [this](int n) {
    model = drift::ds::model::Model{metamodel};
    std::string classes;
    for (int i = 0; i < n; ++i) classes += "    class C" + std::to_string(i) + (i ? " : C" + std::to_string(i - 1) : "") + " { }\n";
    load("package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n" + classes +
         "    definition up(a, b) {\n      if a inherits b\n      if a inherits c, up(c, b)\n    }\n"
         "    rule r {\n      @requirement REQ-00001-1\n      for class c in p\n      never up(c, c)\n    }\n  }\n}\n");
    const drift::ds::check::Resolver resolver(model);
    drift::ds::check::Evaluator evaluator(model, metamodel, resolver);
    evaluator.run();
    return evaluator.steps();
  };
  const std::size_t small = steps(60), large = steps(120);
  EXPECT_LT(large, 5 * small) << small << " steps for 60 classes, " << large << " for 120";
}

// A pass finds a call's tuples from any argument it knows (REQ-00756-1): two calls to itself, and a step that is a definition.
// @verifies VER-00756-1
TEST_F(TestRuleEvaluation, TheStepsOfTwoCallsStayWithinABound) {
  const auto steps = [this](const std::string& body, int n) {
    model = drift::ds::model::Model{metamodel};
    std::string classes;
    for (int i = 0; i < n; ++i) classes += "    class C" + std::to_string(i) + (i ? " : C" + std::to_string(i - 1) : "") + " { }\n";
    load("package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n" + classes +
         "    definition step(a, b) {\n      if a inherits b\n    }\n"
         "    definition up(a, b) {\n      if step(a, b)\n      if " +
         body +
         "\n    }\n"
         "    rule r {\n      @requirement REQ-00001-1\n      for class c in p\n      never up(c, c)\n    }\n  }\n}\n");
    const drift::ds::check::Resolver resolver(model);
    drift::ds::check::Evaluator evaluator(model, metamodel, resolver);
    evaluator.run();
    return evaluator.steps();
  };
  for (const std::string body : {"step(a, c), up(c, b)", "up(a, c), step(c, b)"}) {
    const std::size_t small = steps(body, 60), large = steps(body, 120);
    EXPECT_LT(large, 5 * small) << body << " " << small << " " << large;
  }
  const std::size_t small = steps("up(a, c), up(c, b)", 60), large = steps("up(a, c), up(c, b)", 120);
  EXPECT_LT(large, 10 * small) << small << " " << large;  // every split of every pair: the cube of the chain
}

// DS-1144: a table is written outside every package, so a package's definition is not in its scope by its bare name;
// the finding says the identity that reaches it, and the table written with that identity reads it (REQ-00023-1)
// @verifies VER-01631-1
TEST_F(TestRuleEvaluation, ADefinitionOutOfScopeIsNamedByTheIdentityThatReachesIt) {
  const std::string package =
      "package p {\n  definition a-source(m) {\n    if m is module, name(m) matches \"^s\"\n  }\n"
      "  module src { class A { } }\n  module other { class B { } }\n}\n";
  load(package + "diagram TB_Sources {\n  kind: table\n  for module m in p\n  column source: m where a-source(m)\n}\n");
  const auto unknown = messages("E-RULE-UNKNOWN");
  ASSERT_EQ(unknown.size(), 1u);
  EXPECT_NE(unknown.front().find("applies 'a-source', which no definition in scope declares; it is declared as p@a-source"),
            std::string::npos)
      << unknown.front();
  model = drift::ds::model::Model{metamodel};
  load(package + "diagram TB_Sources {\n  kind: table\n  for module m in p\n  column source: m where p@a-source(m)\n}\n");
  EXPECT_TRUE(messages("E-RULE-UNKNOWN").empty());
  model = drift::ds::model::Model{metamodel};
  load(package + "diagram TB_Sources {\n  kind: table\n  for module m in p\n  column source: m where no-such(m)\n}\n");
  ASSERT_EQ(messages("E-RULE-UNKNOWN").size(), 1u);
  EXPECT_EQ(messages("E-RULE-UNKNOWN").front().find("declared as"), std::string::npos);  // declared nowhere: no hint
}

// DS-1143 (REQ-01632-1): a design with functions and methods inside the box a range names and outside it
const char* const kFunctionsAndMethods =
    "package p {\n  requirement REQ-00001-1: A thing shall be\n"
    "  module core {\n    function load() -> int\n    class Reader {\n      + read() -> int\n    }\n  }\n"
    "  module other {\n    function save() -> int\n  }\n";

// a range over function|method binds each function and each method inside its box, and a rule is broken by each
// @verifies VER-01632-1
TEST_F(TestRuleEvaluation, ARangeOverSeveralKindsBindsEveryEntityOfAnyOfThem) {
  load(std::string(kFunctionsAndMethods) +
       "  rule inside {\n    @requirement REQ-00001-1\n    for function|method f in p@core\n    never f in p@core\n  }\n}\n");
  EXPECT_TRUE(messages("E-RULE-UNKNOWN").empty());
  const std::vector<std::string> broken = messages("E-RULE-BROKEN");
  const std::set<std::string> told(broken.begin(), broken.end());
  EXPECT_EQ(broken.size(), 2u);
  EXPECT_EQ(told, (std::set<std::string>{"p@inside is broken for f = p@core::load", "p@inside is broken for f = p@core::Reader::read"}));
}

// a table ranges over several kinds as a rule does: a row for each function and each method inside its box
// @verifies VER-01632-1
TEST_F(TestRuleEvaluation, ATableRangesOverSeveralKindsAsARuleDoes) {
  load(std::string(kFunctionsAndMethods) +
       "}\n\ndiagram TB_Calls {\n  kind: table\n  for function|method f in p@core\n  column name: f.name\n}\n");
  ASSERT_EQ(model.tables().size(), 1u);
  std::vector<std::vector<std::string>> rows = model.tables().begin()->second.rows;
  std::sort(rows.begin(), rows.end());
  EXPECT_EQ(rows, (std::vector<std::vector<std::string>>{{"load"}, {"read"}}));
  // a kind written twice is the same kind, kept once: its entities are walked once, the rows the same
  model = drift::ds::model::Model{metamodel};
  load(std::string(kFunctionsAndMethods) +
       "}\n\ndiagram TB_Calls {\n  kind: table\n  for function|method|function f in p@core\n  column name: f.name\n}\n");
  ASSERT_EQ(model.formulas().count("diagram:TB_Calls"), 1u);
  EXPECT_EQ(model.formulas().at("diagram:TB_Calls").ranges.front().kinds, (std::vector<std::string>{"function", "method"}));
  ASSERT_EQ(model.tables().size(), 1u);
  rows = model.tables().begin()->second.rows;
  std::sort(rows.begin(), rows.end());
  EXPECT_EQ(rows, (std::vector<std::vector<std::string>>{{"load"}, {"read"}}));
}

// each kind a range names is a kind of the language: the one that is not is named, the others are not
// @verifies VER-01632-1
TEST_F(TestRuleEvaluation, AKindOfARangeThatIsNoKindOfTheLanguageIsNamed) {
  load(std::string(kFunctionsAndMethods) +
       "  rule inside {\n    @requirement REQ-00001-1\n    for function|methd f\n    never f in p@core\n  }\n}\n");
  const std::vector<std::string> unknown = messages("E-RULE-UNKNOWN");
  ASSERT_EQ(unknown.size(), 1u);
  EXPECT_NE(unknown.front().find("ranges over 'methd', which is no kind of the language"), std::string::npos) << unknown.front();
  EXPECT_TRUE(messages("E-RULE-BROKEN").empty());  // not evaluated
}

// DS-1146 (REQ-01633-1): one class every rule below breaks, each rule with the severity written, or none
std::string kSeverities(const std::string& rules) {
  return "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n    class A { }\n" + rules + "  }\n}\n";
}
std::string severityRule(const std::string& name, const std::string& severity) {
  return "    rule " + name + " {\n      @requirement REQ-00001-1\n" + (severity.empty() ? "" : "      severity: " + severity + "\n") +
         "      for class c in p\n      never c is class\n    }\n";
}

// a broken warning rule is W-RULE-BROKEN, with E-RULE-BROKEN's message; an error rule, or one with no severity, is E-RULE-BROKEN
// @verifies VER-01633-1
TEST_F(TestRuleEvaluation, AWarningRuleIsBrokenAsAWarningAndAnyOtherAsAnError) {
  load(kSeverities(severityRule("pending", "warning") + severityRule("strict", "error") + severityRule("plain", "")));
  EXPECT_EQ(messages("W-RULE-BROKEN"), (std::vector<std::string>{"p@m::pending is broken for c = p@m::A"}));
  const std::vector<std::string> errors = messages("E-RULE-BROKEN");
  EXPECT_EQ(std::set<std::string>(errors.begin(), errors.end()),
            (std::set<std::string>{"p@m::plain is broken for c = p@m::A", "p@m::strict is broken for c = p@m::A"}));
  EXPECT_TRUE(messages("W-FIELD-VALUE").empty());
  EXPECT_TRUE(messages("W-FIELD-UNKNOWN").empty());
}

// a severity that is neither error nor warning is W-FIELD-VALUE, and the rule is decided as an error rule
// @verifies VER-01633-1
TEST_F(TestRuleEvaluation, ASeverityThatIsNeitherIsAFieldFindingAndDecidedAsAnError) {
  load(kSeverities(severityRule("odd", "fatal")));
  EXPECT_EQ(messages("W-FIELD-VALUE").size(), 1u);
  EXPECT_EQ(messages("E-RULE-BROKEN"), (std::vector<std::string>{"p@m::odd is broken for c = p@m::A"}));
  EXPECT_TRUE(messages("W-RULE-BROKEN").empty());
}

// direct containment beside containment at any depth (DS-1141): the plants of a glasshouse itself, not its benches'.
// garden@glasshouse holds Vine and the module bench, which holds Fern: contains is the box an entity
// is declared in, in the one beside it at any depth
const char* const kGarden =
    "package garden {\n"
    "  requirement REQ-00001-1: A glasshouse shall keep its plants on its benches\n"
    "  module glasshouse {\n"
    "    class Vine {}\n"
    "    module bench {\n"
    "      class Fern {}\n"
    "    }\n"
    "  }\n";

// @verifies VER-01628-1
TEST_F(TestRuleEvaluation, ContainsIsTheBoxAnEntityIsDeclaredInAndInIsAnyBoxAroundIt) {
  load(std::string(kGarden) +
       "  rule own {\n    @requirement REQ-00001-1\n    for module m in garden\n    never m contains c, c is class\n  }\n"
       "  rule around {\n    @requirement REQ-00001-1\n    for module m in garden\n    never c in m, c is class\n  }\n}\n");
  // each breach by its binding, the witness after ": " left aside
  const auto bindings = [&] {
    std::set<std::string> out;
    for (const std::string& m : messages("E-RULE-BROKEN")) out.insert(m.substr(0, m.find(": ")));
    return out;
  };
  EXPECT_EQ(bindings(),
            (std::set<std::string>{
                "garden@own is broken for m = garden@glasshouse", "garden@own is broken for m = garden@glasshouse::bench",
                "garden@around is broken for m = garden@glasshouse", "garden@around is broken for m = garden@glasshouse::bench"}));
  // a module with no class of its own and one a level down: in breaks it, contains does not
  model = drift::ds::model::Model{metamodel};
  load(std::string("package garden {\n  requirement REQ-00001-1: A glasshouse shall keep its plants on its benches\n"
                   "  module glasshouse {\n    module bench {\n      class Fern {}\n    }\n  }\n") +
       "  rule own {\n    @requirement REQ-00001-1\n    for module m in garden\n    never m contains c, c is class\n  }\n"
       "  rule around {\n    @requirement REQ-00001-1\n    for module m in garden\n    never c in m, c is class\n  }\n}\n");
  EXPECT_EQ(bindings(), (std::set<std::string>{"garden@own is broken for m = garden@glasshouse::bench",
                                               "garden@around is broken for m = garden@glasshouse",
                                               "garden@around is broken for m = garden@glasshouse::bench"}));
  EXPECT_TRUE(messages("W-RULE-NEVER-MATCHES").empty());
}

// a requirement is in the box it is written in, as in reads it, and contained by none: what holds it is what satisfies it
// (DS-1141, as ds reads it today; whether contains should read the written-in box as in does is open)
// @verifies VER-01628-1
TEST_F(TestRuleEvaluation, ARequirementIsInTheBoxItIsWrittenInAndContainedByNone) {
  load(
      "package garden {\n  requirement REQ-00001-1: A glasshouse shall keep its plants on its benches\n"
      "  module glasshouse {\n    class Vine {\n      requirement REQ-00002-1: A vine shall name its grape\n    }\n  }\n"
      "  rule written {\n    @requirement REQ-00001-1\n    for requirement r\n    never r in garden@glasshouse\n  }\n"
      "  rule held {\n    @requirement REQ-00001-1\n    for requirement r\n    never x contains r\n  }\n}\n");
  const std::vector<std::string> broken = messages("E-RULE-BROKEN");
  ASSERT_EQ(broken.size(), 1u);
  EXPECT_NE(broken.front().find("garden@written is broken for r = REQ-00002-1"), std::string::npos) << broken.front();
}

// the types a signature names, declared or not (DS-1142): an interface may give back dict, and no rule could see it
const char* const kLetters =
    "package post {\n"
    "  requirement REQ-00001-1: A counter shall hand over letters, never loose sheets\n"
    "  module office {\n"
    "    class Letter {}\n"
    "    interface ICounter {\n"
    "      operation letters(id: str) -> list[dict]\n"
    "      operation letter(id: str) -> Letter\n"
    "      operation stamp(data: dict) -> str\n"
    "    }\n"
    "    class Locker {\n"
    "      + kept: dict[str, Letter]\n"
    "      + words: Dictionary\n"
    "      + find(q: dict) -> Letter\n"
    "    }\n"
    "  }\n";

// @verifies VER-01629-1
TEST_F(TestRuleEvaluation, ARuleReadsEveryTypeNameASignatureNamesWithHas) {
  load(std::string(kLetters) +
       "  rule no-dict {\n    @requirement REQ-00001-1\n    for operation|method o in post\n    never has(o.types, \"dict\")\n  }\n"
       "  rule no-dict-held {\n    @requirement REQ-00001-1\n    for attribute a in post\n    never has(a.types, \"dict\")\n  }\n"
       "  rule a-letter {\n    @requirement REQ-00001-1\n    for operation o in post@office::ICounter\n    where o.name = \"letter\"\n"
       "    holds has(o.types, \"Letter\")\n  }\n}\n");
  EXPECT_TRUE(messages("E-RULE-UNKNOWN").empty());
  const std::vector<std::string> broken = messages("E-RULE-BROKEN");
  const std::set<std::string> told(broken.begin(), broken.end());
  // in a list's brackets, in a parameter and in what a method gives back; an attribute's type, and not a Dictionary
  EXPECT_EQ(told, (std::set<std::string>{"post@no-dict is broken for o = post@office::ICounter::letters",
                                         "post@no-dict is broken for o = post@office::ICounter::stamp",
                                         "post@no-dict is broken for o = post@office::Locker::find",
                                         "post@no-dict-held is broken for a = post@office::Locker::kept"}));
  // each name once, in the order written, a declared class among them; a name nothing declares is related to nothing
  const drift::ds::model::Entity* letters = model.find("post@office::ICounter::letters");
  ASSERT_NE(letters, nullptr);
  EXPECT_EQ(letters->field("types"), "str, list, dict");
  EXPECT_EQ(model.find("post@office::Locker::kept")->field("types"), "dict, str, Letter");
  EXPECT_TRUE(model.index().from("post@office::ICounter::letters").empty());
}

// has names a list of names: a field no kind declares so is told, a variable only has reads is unbound, and no
// definition takes its name (DS-1142)
// @verifies VER-01629-1
TEST_F(TestRuleEvaluation, HasReadsAListOfWhatAPositiveLiteralBindsAndNoDefinitionTakesItsName) {
  load(std::string(kLetters) +
       "  rule on-returns {\n    @requirement REQ-00001-1\n    for operation o in post\n    never has(o.returns, \"dict\")\n  }\n"
       "  rule unbound {\n    @requirement REQ-00001-1\n    for operation o in post\n    never has(x.types, \"dict\")\n  }\n"
       "  definition has(c) {\n    if c is class\n  }\n}\n");
  const std::vector<std::string> unknown = messages("E-RULE-UNKNOWN");
  ASSERT_EQ(unknown.size(), 1u);
  EXPECT_NE(unknown.front().find("o.returns with has, and no kind declares returns a list of names"), std::string::npos) << unknown.front();
  const std::vector<std::string> unsafe = messages("E-RULE-UNSAFE");
  ASSERT_EQ(unsafe.size(), 1u);
  EXPECT_NE(unsafe.front().find("leaves the variable 'x' unbound"), std::string::npos) << unsafe.front();
  const std::vector<std::string> reserved = messages("E-RULE-RESERVED");
  ASSERT_EQ(reserved.size(), 1u);
  EXPECT_NE(reserved.front().find("takes the name 'has', which a rule reads as has(x.f, v)"), std::string::npos) << reserved.front();
  EXPECT_TRUE(messages("E-RULE-BROKEN").empty());
}

// what a behaviour holds: the type names its locals and participants name, a frame's among them (DS-1174)
// @verifies VER-01650-1
TEST_F(TestRuleEvaluation, ARuleReadsTheTypeNamesABehavioursLocalsAndParticipantsNameWithHas) {
  std::string letters(kLetters);
  letters.resize(letters.size() - std::string("  }\n").size());  // the module left open for its behaviours
  load(letters +
       "    sequence Locker::find {\n      local rows: list[dict]\n      return q\n    }\n"
       "    sequence ICounter::letter {\n      participant locker: Locker\n      alt it is kept / kept {\n        local words: "
       "Dictionary\n      "
       "}\n"
       "      return id\n    }\n  }\n"
       "  rule no-dict-held {\n    @requirement REQ-00001-1\n    for sequence s in post\n    never has(s.types, \"dict\")\n  }\n}\n");
  EXPECT_TRUE(messages("E-RULE-UNKNOWN").empty());
  const std::vector<std::string> broken = messages("E-RULE-BROKEN");
  ASSERT_EQ(broken.size(), 1u);  // list[dict] in find's local; a Dictionary and a Locker are no dict
  EXPECT_NE(broken.front().find("post@no-dict-held is broken for s = post@office::Locker::find"), std::string::npos) << broken.front();
  const drift::ds::model::Entity* letter = model.find("post@office::ICounter::letter::sequence");
  ASSERT_NE(letter, nullptr);
  EXPECT_EQ(letter->field("types"), "Locker, Dictionary");
}

// a templated method's or function's own parameters are no type its behaviour holds, as they are none of its signature's (DS-1193):
// resolved, the sequence's types leave them out; a real class of the same name elsewhere is shadowed, as for a member
// @verifies VER-01650-1
TEST_F(TestRuleEvaluation, ABehavioursTypesLeaveOutItsMethodsOwnTemplateParameters) {
  load(
      "package shop {\n  module other {\n    class U { }\n  }\n  module till {\n"
      "    class Shelf {\n      + pick<U>(x: U) -> none\n      + keep<U>(x: U) -> none\n    }\n"
      "    sequence Shelf::pick {\n      local held: list[U]\n      return none\n    }\n"
      "    sequence Shelf::keep {\n      local one: U\n      return none\n    }\n"
      "    function choose<V>(x: V) -> none\n"
      "    sequence choose {\n      local held: dict[str, V]\n      return none\n    }\n  }\n"
      "  rule no-parameter-held {\n    @requirement REQ-00001-1\n    for sequence s in shop\n    never has(s.types, \"U\")\n  }\n}\n");
  EXPECT_TRUE(messages("E-RULE-UNKNOWN").empty());
  EXPECT_TRUE(messages("E-RULE-BROKEN").empty());
  const drift::ds::model::Entity* pick = model.find("shop@till::Shelf::pick::sequence");
  ASSERT_NE(pick, nullptr);
  EXPECT_EQ(pick->field("types"), "list");
  const drift::ds::model::Entity* keep = model.find("shop@till::Shelf::keep::sequence");
  ASSERT_NE(keep, nullptr);
  EXPECT_EQ(keep->fields.count("types"), 0u);  // its one name was the parameter: no field, as the binder writes none
  const drift::ds::model::Entity* choose = model.find("shop@till::choose::sequence");  // a templated function's, too
  ASSERT_NE(choose, nullptr);
  EXPECT_EQ(choose->field("types"), "dict, str");
}

}  // namespace
