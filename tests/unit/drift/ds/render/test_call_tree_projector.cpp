#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/CallTreeProjector.hpp"

namespace {

/// A call tree's body (DS-675), projected straight from the calltree corpus.
class TestCallTreeProjector : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::render::IrDocument body;

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/calltree")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    body = drift::ds::render::CallTreeProjector(model, metamodel).project(*model.find("diagram:CALLTREE_main"));
  }
};

TEST_F(TestCallTreeProjector, TheRootIsTheFunctionAndEachCallABoxUnderIt) {
  ASSERT_FALSE(body.nodes.empty());
  EXPECT_EQ(body.nodes[0].id, "walk@tree::main");
  EXPECT_EQ(body.nodes[0].label, "main");
  for (const auto& e : body.edges) EXPECT_EQ(e.kind, "call");
}

TEST_F(TestCallTreeProjector, RecursionIsSaidOnTheBoxThatEndsThePath) {
  int recursions = 0;
  for (const auto& n : body.nodes) recursions += n.stereotype == "↺ recursion";
  EXPECT_EQ(recursions, 1);
}

TEST_F(TestCallTreeProjector, TheLoopIsSaidOnceInTheCallersBox) {
  bool said = false;
  for (const auto& n : body.nodes)
    if (n.label == "visit" && n.stereotype.empty())
      for (const auto& section : n.sections) said = said || section.at(0) == "⟳ each entry of the folder";
  EXPECT_TRUE(said);
}

TEST_F(TestCallTreeProjector, ACallsBoxSaysWhereItSitsAndItsArrowSaysNothing) {
  bool folder = false;
  for (const auto& n : body.nodes)
    if (!n.sections.empty() && n.sections[0][0] == "at ⟳ [folder]") folder = true;  // visit, called back in a folder
  EXPECT_TRUE(folder);
  for (const auto& e : body.edges) EXPECT_TRUE(e.label.empty());
}

TEST_F(TestCallTreeProjector, EachBoxIsNamedByWhatItCallsBeforeTheBarSoAViewerLightsEveryCallOfIt) {
  int loads = 0;
  for (const auto& n : body.nodes) {
    if (n.label != "load") continue;
    ++loads;
    EXPECT_EQ(n.id.substr(0, n.id.find('|')), "walk@tree::load") << n.id;
  }
  EXPECT_EQ(loads, 2);  // through visit and through scan: two boxes, one identity
}

}  // namespace
