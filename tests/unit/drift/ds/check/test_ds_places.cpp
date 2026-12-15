#include <gtest/gtest.h>

#include <string>

#include "drift/ds/check/DsPlaces.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

/// Where DriftSpec read an entity, as the facts place it (DS-1201 T4-0).
class TestDsPlaces : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestDsPlaces, AnEntityIsWhereTheFactsPlaceIt) {
  drift::ds::model::Entity e;
  e.kind = drift::ds::model::Kind::Package;
  e.id = "p";
  e.name = "p";
  e.location.file = "/w/p.ds";
  e.location.line = 3;
  model.declare(e);
  const drift::ds::check::Facts facts(model, metamodel);
  const drift::ds::check::DsPlaces places(facts);
  EXPECT_EQ(places.of("p").file, facts.locationOf("p").file);
  EXPECT_EQ(places.of("p").line, facts.locationOf("p").line);
  EXPECT_EQ(places.of("nobody").file, facts.locationOf("nobody").file);
}

}  // namespace
