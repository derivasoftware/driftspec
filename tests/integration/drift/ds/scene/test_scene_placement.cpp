#include <gtest/gtest.h>

#include <functional>
#include <map>
#include <string>

#include "drift/core/layout/EngineFactory.hpp"
#include "drift/core/layout/Graph.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/Layout.hpp"
#include "drift/ds/scene/Projection.hpp"

namespace {

/// The boxes of a placement by the identities of their frames, which the engine numbers in the order the graph is read:
/// the root first, then each frame followed by its kids and its ports.
std::map<std::string, drift::core::layout::Box> byId(const drift::core::layout::Frame& root, const drift::core::layout::Placement& placed) {
  std::map<std::string, drift::core::layout::Box> out;
  std::size_t n = 0;
  std::function<void(const drift::core::layout::Frame&)> walk = [&](const drift::core::layout::Frame& f) {
    if (n < placed.boxes.size()) out[f.id] = placed.boxes[n];
    ++n;
    for (const drift::core::layout::Frame& k : f.kids) walk(k);
    for (const drift::core::layout::Frame& p : f.ports) walk(p);
  };
  walk(root);
  return out;
}

/// The scene places its boxes with the layout's packing engine (REQ-00189-2): every box of the scene's document is
/// where that engine places the projection's frames, over examples/hola.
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

TEST_F(TestScenePlacement, EveryBoxOfTheSceneIsWhereThePackingEnginePlacesTheProjectionsFrames) {
  const drift::core::scene::SceneDocument doc = drift::ds::scene::Layout(model, metamodel).place();
  const drift::ds::scene::Projection full(model, metamodel, false);
  drift::core::layout::Graph graph;
  graph.root = &full.root();
  const auto boxes = byId(full.root(), drift::core::layout::EngineFactory::packing()->place(graph));
  ASSERT_FALSE(doc.nodes.empty());
  for (const auto& n : doc.nodes) {
    const auto it = boxes.find(n.id);
    ASSERT_NE(it, boxes.end()) << n.id;
    EXPECT_DOUBLE_EQ(n.full.x, it->second.x) << n.id;
    EXPECT_DOUBLE_EQ(n.full.y, it->second.y) << n.id;
    EXPECT_DOUBLE_EQ(n.full.w, it->second.w) << n.id;
    EXPECT_DOUBLE_EQ(n.full.h, it->second.h) << n.id;
  }
}

}  // namespace
