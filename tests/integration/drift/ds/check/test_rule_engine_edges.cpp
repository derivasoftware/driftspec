// @verifies VER-00758-2
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// Answers of the rule engine that no test held: one changed line in each passed the whole suite.
class TestRuleEngineEdges : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& text, const drift::ds::check::Selection& selection = drift::ds::check::Selection::every()) {
    model = drift::ds::model::Model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("a.ds", text);
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel, selection)->run(binder.notes());
  }

  std::vector<std::string> messages(const std::string& code) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.message);
    return out;
  }

  /// How many of three classes, counting 2, 3 and 10, a never breaks.
  std::size_t brokenBy(const std::string& claim) {
    load(
        "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n"
        "    class Two {\n      count: 2\n    }\n    class Three {\n      count: 3\n    }\n    class Ten {\n      count: 10\n    }\n"
        "    rule r {\n      @requirement REQ-00001-1\n      for class c in p\n      never " +
        claim + "\n    }\n  }\n}\n");
    return messages("E-RULE-BROKEN").size();
  }
};

TEST_F(TestRuleEngineEdges, AnOrderingComparisonLeavesOutOrTakesInItsBound) {
  EXPECT_EQ(brokenBy("c.count < 3"), 1u);
  EXPECT_EQ(brokenBy("c.count <= 3"), 2u);
  EXPECT_EQ(brokenBy("c.count > 3"), 1u);
  EXPECT_EQ(brokenBy("c.count >= 3"), 2u);
}

TEST_F(TestRuleEngineEdges, AFieldThatIsANumberComparesAsANumber) {
  EXPECT_EQ(brokenBy("c.count = 3"), 1u);
  EXPECT_EQ(brokenBy("c.count != 3"), 2u);
  EXPECT_EQ(brokenBy("c.count > 9"), 1u);  // as text, 10 comes before 9
}

// a rule over `classes` classes, each of which breaks it
static std::string brokenByEvery(int classes) {
  std::string text = "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n";
  for (int c = 0; c < classes; ++c) text += "    class C" + std::to_string(c) + " { }\n";
  return text + "    rule r {\n      @requirement REQ-00001-1\n      for class c in p\n      never c is class\n    }\n  }\n}\n";
}

TEST_F(TestRuleEngineEdges, ABrokenRuleIsToldTenTimesAndTheRestCounted) {
  const auto told = [this](int classes) {
    load(brokenByEvery(classes));
    return messages("E-RULE-BROKEN");
  };
  EXPECT_EQ(told(10).size(), 10u);
  const auto twelve = told(12);
  ASSERT_EQ(twelve.size(), 11u);
  EXPECT_NE(twelve.back().find("2 more times"), std::string::npos) << twelve.back();
}

// @verifies VER-01630-1
TEST_F(TestRuleEngineEdges, EveryBreachIsToldWhenEveryBreachIsAsked) {
  // DS-1140: asked for every breach, a rule broken twelve times gives twelve findings, each naming what breaks it,
  // and no count of the rest
  load(brokenByEvery(12), drift::ds::check::Selection::every().withEveryBreach());
  const auto told = messages("E-RULE-BROKEN");
  ASSERT_EQ(told.size(), 12u);
  for (const auto& m : told) EXPECT_EQ(m.find("more times"), std::string::npos) << m;
  for (int c = 0; c < 12; ++c) {
    const std::string name = "C" + std::to_string(c) + " ";
    EXPECT_TRUE(std::any_of(told.begin(), told.end(), [&](const std::string& m) { return (m + " ").find(name) != std::string::npos; }))
        << name;
  }
}

TEST_F(TestRuleEngineEdges, AVariableRangedTwiceIsWhatBothRangesHold) {
  load(
      "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n    class A { }\n    class B { }\n  }\n"
      "  module n {\n    class C { }\n  }\n"
      "  rule r {\n    @requirement REQ-00001-1\n    for class c in p@m, class c in p\n    never c is class\n  }\n}\n");
  EXPECT_EQ(messages("E-RULE-BROKEN").size(), 2u);  // A and B, and not C
}

TEST_F(TestRuleEngineEdges, ARelatedColumnWritesAnAnswerFoundTwoWaysOnce) {
  load(
      "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n"
      "    class A {\n      @requirement REQ-00001-1\n      + one() -> void\n      + two() -> void\n    }\n  }\n}\n\n"
      "diagram TB_T {\n  kind: table\n  for requirement q in p\n  column id: q.id\n"
      "  column by: x where x satisfies q, m in x, m is method\n}\n");
  ASSERT_EQ(model.tables().size(), 1u);
  EXPECT_EQ(model.tables().begin()->second.rows, (std::vector<std::vector<std::string>>{{"REQ-00001-1", "A"}}));
}

// @verifies VER-00759-2
TEST_F(TestRuleEngineEdges, AnOperationThatFailsNothingHasNoFailureNamedNothing) {
  load(
      "package p {\n  module m {\n    class A {\n      + quiet() -> void fails nothing\n      + loud() -> void fails Broken\n    }\n  "
      "}\n}\n");
  ASSERT_NE(model.find("p@m::A::quiet"), nullptr);
  EXPECT_EQ(model.find("p@m::A::quiet")->field("escapes"), "");
  EXPECT_EQ(model.find("p@m::A::loud")->field("escapes"), "Broken");
}

}  // namespace
