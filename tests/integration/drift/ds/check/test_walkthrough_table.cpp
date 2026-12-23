// @verifies VER-01573-1
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A walkthrough's step on a table (REQ-01572-1, DS-921): a row is drawn, named by what it stands for: a written
/// table's row by the entity its first for binds, a machine's row by the operation its event names.
class TestWalkthroughTable : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& steps) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("shop.ds",
                                 "package shop {\n"
                                 "  requirement REQ-00001-1 {\n"
                                 "    title: The desk shall sell an item\n"
                                 "    status: draft\n"
                                 "  }\n"
                                 "  module store {\n"
                                 "    class Order {\n"
                                 "      + pay() -> void\n"
                                 "      + cancel() -> void\n"
                                 "      + note() -> void\n"
                                 "    }\n"
                                 "    state Order {\n"
                                 "      initial Open\n"
                                 "      Open -> Paid on pay\n"
                                 "      Open -> Cancelled on cancel\n"
                                 "    }\n"
                                 "  }\n"
                                 "}\n"
                                 "diagram TB_Order {\n"
                                 "  kind: table\n"
                                 "  include: shop@store::Order\n"
                                 "}\n"
                                 "diagram TB_Reqs {\n"
                                 "  kind: table\n"
                                 "  for requirement r in shop\n"
                                 "  column requirement: r.id\n"
                                 "  column title: r.title\n"
                                 "}\n"));
    const auto file = parser.parseText("walk.ds", "diagram WALK_Tables {\n  kind: walkthrough\n  title: The tables\n" + steps + "}\n");
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }
  /// The messages of one code, each after its subject.
  std::vector<std::string> said(const std::string& code) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.subject + ": " + f.message);
    return out;
  }
};

/// A step that lights a row of either table, and points its callout at it, is told nothing.
TEST_F(TestWalkthroughTable, AStepThatLightsARowOfATableByWhatItStandsForIsToldNothing) {
  load(
      "  step A requirement {\n    show: TB_Reqs\n    focus: REQ-00001-1\n    at: REQ-00001-1\n    text: The first.\n  }\n"
      "  step Paying {\n    show: TB_Order\n    focus: shop@store::Order::pay\n    highlight: shop@store::Order::cancel\n"
      "    at: shop@store::Order::pay\n    text: Paying takes an open order to paid.\n  }\n");
  EXPECT_TRUE(said("W-WALK-NOT-SHOWN").empty()) << said("W-WALK-NOT-SHOWN").front();
  EXPECT_TRUE(said("W-WALK-AT").empty());
  EXPECT_TRUE(said("W-WALK-UNDECLARED").empty());
}

/// What no row of the table stands for is still not drawn by it: an operation the machine has no event for, and a
/// requirement lit on the machine's table.
TEST_F(TestWalkthroughTable, AStepThatLightsWhatNoRowStandsForIsTold) {
  load(
      "  step A note {\n    show: TB_Order\n    focus: shop@store::Order::note\n    text: Noting is no event.\n  }\n"
      "  step Elsewhere {\n    show: TB_Order\n    focus: REQ-00001-1\n    text: Not a row of this table.\n  }\n");
  const auto told = said("W-WALK-NOT-SHOWN");
  ASSERT_EQ(told.size(), 2u);
  EXPECT_NE(told[0].find("shop@store::Order::note"), std::string::npos) << told[0];
  EXPECT_NE(told[1].find("REQ-00001-1"), std::string::npos) << told[1];
}

}  // namespace
