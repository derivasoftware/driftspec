#include <gtest/gtest.h>

#include <string>

#include "DsPlacement.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/scene/Placer.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// The scene's boxes are placed by driftcore from its measures, where ds's own placement put them, with the layout's
/// packing engine (REQ-00189-2): every box the core places is where that engine places the projection's frames, with
/// and without private members, over examples/hola (DS-1348).
class TestScenePlacement : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola")) binder.bind(f);
    drift::ds::check::Context context(model, metamodel);
    const auto checkSteps = drift::ds::check::StepFactory::of(context);
    drift::ds::check::Checker(context, checkSteps).run(binder.notes());
  }
};

// @verifies VER-00209-2
TEST_F(TestScenePlacement, EveryBoxOfTheSceneIsWhereThePackingEnginePlacesTheProjectionsFrames) {
  // the whole scene: the core's arranging rules read its links (inheritance), which the layers add
  const drift::core::scene::SceneDocument doc = drift::ds::scene::Scene(model, metamodel).build();
  const drift::ds::testing::DsPlacement ds(model, metamodel);
  const drift::core::scene::Placer placer(doc, doc.placement);
  const drift::core::scene::PlacedScene full = placer.place({});
  const drift::core::scene::PlacedScene lean = placer.place({{"*", "hide-private", "yes"}}, &full.widths);
  ASSERT_FALSE(doc.nodes.empty());
  for (std::size_t i = 0; i < doc.nodes.size(); ++i) {
    const auto& n = doc.nodes[i];
    const auto it = ds.full().find(n.id);
    ASSERT_NE(it, ds.full().end()) << n.id;
    EXPECT_NEAR(full.boxes[i].x, it->second.x, 1e-6) << n.id;
    EXPECT_NEAR(full.boxes[i].y, it->second.y, 1e-6) << n.id;
    EXPECT_NEAR(full.boxes[i].w, it->second.w, 1e-6) << n.id;
    EXPECT_NEAR(full.boxes[i].h, it->second.h, 1e-6) << n.id;
    const auto l = ds.lean().find(n.id);
    EXPECT_EQ(lean.shown[i], l != ds.lean().end()) << n.id;
    if (lean.shown[i] && l != ds.lean().end()) {
      EXPECT_NEAR(lean.boxes[i].x, l->second.x, 1e-6) << n.id;
      EXPECT_NEAR(lean.boxes[i].w, l->second.w, 1e-6) << n.id;
    }
  }
}

}  // namespace
