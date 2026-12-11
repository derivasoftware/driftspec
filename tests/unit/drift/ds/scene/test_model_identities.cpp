#include <gtest/gtest.h>

#include "drift/core/scene/IIdentities.hpp"
#include "drift/ds/scene/ModelIdentities.hpp"

namespace {

using drift::ds::scene::ModelIdentities;

/// What driftcore's scene and viewer ask a tool about its behaviour identities, answered as ds's model::Identity reads
/// them (DS-1072): the subject a behaviour or a step in it belongs to, and the scenario it is written for.
TEST(TestModelIdentities, ABehaviourAndAStepInItNameTheirSubjectAndScenarioAsTheModelReadsThem) {
  const drift::core::scene::IIdentities& identities = ModelIdentities::shared();
  EXPECT_EQ(identities.subject("p@m::C::run::sequence/out::m2"), "p@m::C::run");
  EXPECT_EQ(identities.subject("p@m::C::run::sequence"), "p@m::C::run");
  EXPECT_EQ(identities.scenario("p@m::C::run::sequence/out::m2"), "out");
  EXPECT_EQ(identities.scenario("p@m::C::run::sequence::m2"), "");
  EXPECT_EQ(identities.subject("p@m::C::run"), "");
  EXPECT_EQ(&ModelIdentities::shared(), &ModelIdentities::shared());
}

}  // namespace
