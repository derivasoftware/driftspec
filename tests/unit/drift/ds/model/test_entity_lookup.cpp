#include <gtest/gtest.h>

#include <map>
#include <string>

#include "drift/ds/model/EntityLookup.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::ds::model::Entity;
using drift::ds::model::EntityLookup;

using Entities = std::map<std::string, Entity>;

Entity named(const std::string& id) {
  Entity e;
  e.id = id;
  return e;
}

/// The model's entities by identity in constant time, views of the map it is asked about (DS-703, REQ-00001-1).
class TestEntityLookup : public ::testing::Test {
 protected:
  Entities entities{{"shop@cart::Cart", named("shop@cart::Cart")}, {"shop@cart::Item", named("shop@cart::Item")}};
  EntityLookup lookup;
};

TEST_F(TestEntityLookup, FindsWhatTheMapKeepsAndNothingElse) {
  Entity* cart = lookup.find(entities, "shop@cart::Cart");
  ASSERT_NE(cart, nullptr);
  EXPECT_EQ(cart, &entities.at("shop@cart::Cart"));  // the map's own entity, not a copy
  EXPECT_EQ(lookup.find(entities, "shop@cart::Order"), nullptr);
}

TEST_F(TestEntityLookup, AnEntityThatEntersIsFoundAtOnce) {
  ASSERT_EQ(lookup.find(entities, "shop@cart::Order"), nullptr);  // built
  auto entered = entities.emplace("shop@cart::Order", named("shop@cart::Order")).first;
  lookup.entered(entities, entered->first, entered->second);
  EXPECT_EQ(lookup.find(entities, "shop@cart::Order"), &entered->second);
}

TEST_F(TestEntityLookup, AnotherMapIsAskedAboutItself) {
  ASSERT_NE(lookup.find(entities, "shop@cart::Cart"), nullptr);
  Entities copy = entities;  // a copied model's map: the views of the first must not answer for it
  EXPECT_EQ(lookup.find(copy, "shop@cart::Cart"), &copy.at("shop@cart::Cart"));
}

TEST_F(TestEntityLookup, ForgottenItIsBuiltAgainFromTheMapAsItIsNow) {
  ASSERT_NE(lookup.find(entities, "shop@cart::Item"), nullptr);
  auto moved = entities.extract("shop@cart::Item");  // an identity moves, as a rename moves it
  moved.key() = "shop@cart::Line";
  entities.insert(std::move(moved));
  lookup.forget();
  EXPECT_EQ(lookup.find(entities, "shop@cart::Item"), nullptr);
  EXPECT_EQ(lookup.find(entities, "shop@cart::Line"), &entities.at("shop@cart::Line"));
}

/// DS-1116: the lookup knows the map it was built from by its address, and a model assigned over another keeps its
/// map's address while every entity in it changes. A model assigned the copy it was before is asked about itself: its
/// entities now, and no entity it held between.
TEST(TestEntityLookupInAModel, AModelAssignedOverItselfIsAskedAboutWhatItHoldsNow) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model(metamodel);
  Entity cart = named("shop@cart::Cart");
  cart.kind = drift::ds::model::Kind::Class;
  model.declare(cart);
  ASSERT_NE(model.find("shop@cart::Cart"), nullptr);  // the lookup built
  const drift::ds::model::Model before = model;       // its copy, lookup and all
  Entity order = named("shop@cart::Order");
  order.kind = drift::ds::model::Kind::Class;
  model.declare(order);
  ASSERT_NE(model.find("shop@cart::Order"), nullptr);
  model = before;  // the same map, at the same address, holding what it held before
  EXPECT_EQ(model.find("shop@cart::Order"), nullptr);
  const Entity* found = model.find("shop@cart::Cart");
  ASSERT_NE(found, nullptr);
  EXPECT_EQ(found, &model.entities().at("shop@cart::Cart"));  // the entity its map holds now, not one it freed
}

}  // namespace
