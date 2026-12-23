// @verifies VER-01400-1
#include <gtest/gtest.h>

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
#include "drift/ds/query/Walk.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// A group frame (DDEV-1697), over tests/corpus/groups: a stretch of steps named in prose that always happens.
class TestGroups : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/groups")) {
      ASSERT_FALSE(f.hasSyntaxErrors) << f.path << ": " << f.errorDetail;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  /// The operations a path calls, in order.
  std::vector<std::string> path(const std::string& sequence, const std::string& scenario) const {
    std::vector<std::string> out;
    for (const auto& t : drift::ds::query::Walker(model).steps(sequence, scenario)) out.push_back(model.find(t.message)->field("op"));
    return out;
  }

  std::vector<std::string> said(const std::string& code) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.message.substr(0, f.message.find(" when")));
    return out;
  }
};

TEST_F(TestGroups, AGroupIsAFrameThatKeepsItsProseAndHoldsItsSteps) {
  const drift::ds::model::Entity* group = model.find("shop@store::Desk::sell::sequence::f0");
  ASSERT_NE(group, nullptr);
  EXPECT_EQ(group->kind, drift::ds::model::Kind::Frame);
  EXPECT_EQ(group->field("kind"), "group");
  EXPECT_EQ(group->field("condition"), "entry: the order is taken");
  int held = 0;
  for (const auto& r : model.index().from(group->id)) held += r.kind == "contains";
  EXPECT_EQ(held, 1);
}

TEST_F(TestGroups, EveryPathRunsTheStepsOfAGroup) {
  const std::string sell = "shop@store::Desk::sell::sequence";
  EXPECT_EQ(path(sell, ""), (std::vector<std::string>{"pay", "ship"}));               // the opt names a scenario: off the default path
  EXPECT_EQ(path(sell, "noted"), (std::vector<std::string>{"pay", "note", "ship"}));  // the path of a scenario named after it
}

TEST_F(TestGroups, AMachineFindsItsReceiverAsTheStepsOfAGroupLeaveIt) {
  EXPECT_EQ(said("W-STATE-ORDER"), (std::vector<std::string>{"Desk::rush calls order.cancel()"}));  // not hold: an opt may not happen
}

TEST_F(TestGroups, ASequenceDiagramDrawsAGroupAsAFrameNamedByItsProse) {
  const auto ir = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:SEQ_Sell"));
  std::vector<std::string> frames;
  for (const auto& n : ir["nodes"])
    if (n.value("kind", "") == "frame") frames.push_back(n.value("classifier", "") + "|" + n.value("label", ""));
  EXPECT_EQ(frames, (std::vector<std::string>{"group|group entry: the order is taken", "opt|opt the customer asks for a note"}));
}

}  // namespace
