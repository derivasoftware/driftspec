#include <gtest/gtest.h>

#include "drift/core/scene/Map.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/scene/Layers.hpp"
#include "drift/ds/scene/ModelIdentities.hpp"

namespace {

/// The one place that names the concrete layers (DS-390): it makes each, in the order they decorate, over the model
/// and the map it is given, and makes them anew each time it is asked.
TEST(TestLayerFactory, ItMakesEveryLayerInTheOrderTheyDecorate) {
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::model::Model model{metamodel};
  const drift::core::scene::Map map({}, drift::ds::scene::ModelIdentities::shared());
  const auto first = drift::ds::scene::LayerFactory::of(model, metamodel, map);
  ASSERT_EQ(first.size(), 5u);
  EXPECT_NE(dynamic_cast<drift::ds::scene::StructureLayer*>(first[0].get()), nullptr);
  EXPECT_NE(dynamic_cast<drift::ds::scene::BehaviourLayer*>(first[1].get()), nullptr);
  EXPECT_NE(dynamic_cast<drift::ds::scene::TraceLayer*>(first[2].get()), nullptr);
  EXPECT_NE(dynamic_cast<drift::ds::scene::RulesLayer*>(first[3].get()), nullptr);
  EXPECT_NE(dynamic_cast<drift::ds::scene::WalkthroughLayer*>(first[4].get()), nullptr);  // DS-471
  const auto second = drift::ds::scene::LayerFactory::of(model, metamodel, map);
  ASSERT_EQ(second.size(), 5u);
  EXPECT_NE(first[0].get(), second[0].get());  // each asking gets its own layers
}

}  // namespace
