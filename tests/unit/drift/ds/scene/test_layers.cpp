#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/scene/Map.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/Layers.hpp"
#include "drift/ds/scene/ModelIdentities.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

drift::core::scene::Node node(const std::string& id, const std::string& parent) {
  drift::core::scene::Node n;
  n.id = id;
  n.parent = parent;
  return n;
}

/// The map (DS-126): built once from the boxes placed, it says where each identity of the model lands.
TEST(TestMap, AnIdentityLandsOnItselfOrTheNearestBoxThatHoldsIt) {
  const drift::core::scene::Map map({node("p@m", ""), node("p@m::A", "p@m"), node("p@m::A::run", "p@m::A")},
                                    drift::ds::scene::ModelIdentities::shared());
  EXPECT_EQ(map.land("p@m::A"), "p@m::A");
  EXPECT_EQ(map.land("p@m::A::x"), "p@m::A");                       // a member with no row of its own: its class
  EXPECT_EQ(map.land("p@m::A::run::sequence::m0"), "p@m::A::run");  // a message: the member whose behaviour writes it
  EXPECT_EQ(map.land("q@n::B"), "");                                // nothing on the map stands for it
  EXPECT_TRUE(map.has("p@m"));
  EXPECT_EQ(map.parentOf("p@m::A"), "p@m");
  EXPECT_EQ(map.parentOf("p@m"), "");
}

class TestLayers : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(
        parser.parseText("p.ds",
                         "package p {\n  requirement REQ-00001-1: The system shall run\n  module m {\n"
                         "    class A {\n      @requirement REQ-00001-1\n      - b: B\n      + run() -> none\n    }\n"
                         "    class B {\n      + go() -> int\n    }\n    sequence A::run {\n      self -> b.go() -> n\n    }\n  }\n}\n"));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }
};

/// Each perspective draws over the same boxes (DS-126): the layers come in the order they decorate,
/// and each adds its own part of the document.
TEST_F(TestLayers, TheLayersComeInOrderAndEachAddsItsOwnPart) {
  const drift::core::scene::Map map({}, drift::ds::scene::ModelIdentities::shared());
  const auto all = drift::ds::scene::LayerFactory::of(model, metamodel, map);
  ASSERT_EQ(all.size(), 5u);
  EXPECT_NE(dynamic_cast<drift::ds::scene::StructureLayer*>(all[0].get()), nullptr);
  EXPECT_NE(dynamic_cast<drift::ds::scene::BehaviourLayer*>(all[1].get()), nullptr);
  EXPECT_NE(dynamic_cast<drift::ds::scene::TraceLayer*>(all[2].get()), nullptr);
  EXPECT_NE(dynamic_cast<drift::ds::scene::RulesLayer*>(all[3].get()), nullptr);
  EXPECT_NE(dynamic_cast<drift::ds::scene::WalkthroughLayer*>(all[4].get()), nullptr);  // DS-471

  const drift::ds::scene::Scene scene(model, metamodel);
  const drift::core::scene::SceneDocument doc = scene.build();
  EXPECT_FALSE(doc.links.empty());         // structure: A holds B
  EXPECT_FALSE(doc.behaviours.empty());    // behaviour: A::run
  EXPECT_FALSE(doc.requirements.empty());  // trace: REQ-00001-1
}

/// The scene is an object that lasts (DS-126): placed and layered once, it builds the same document
/// every time it is asked.
TEST_F(TestLayers, TheSceneBuildsTheSameDocumentEveryTime) {
  drift::core::emit::JsonSink sink(false, true);  // lent as a door lends it, checked (DS-397)
  const drift::ds::scene::Scene scene(model, metamodel);
  const auto described = [&sink](const drift::core::scene::SceneDocument& d) {  // the scene's description in the sink (DS-398)
    drift::ds::format::DescriptionFactory::scene(d)->describe(sink);
    return sink.result();
  };
  EXPECT_EQ(described(scene.build()), described(scene.build()));
}

}  // namespace
