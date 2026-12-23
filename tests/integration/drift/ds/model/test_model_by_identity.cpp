#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::ds::model::Entity;
using drift::ds::model::Kind;
using drift::ds::model::Model;

Entity declared(const std::string& id) {
  Entity e;
  e.kind = Kind::Class;
  e.id = id;
  e.name = id.substr(id.find_last_of(":") + 1);
  e.scope = id.substr(0, id.find("::"));
  e.location = {"a.ds", 1, 1};
  return e;
}

/// The model asked by identity, through its own interface, whatever it keeps to answer faster (DS-703).
class TestModelByIdentity : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  Model model{metamodel};
};

// @verifies VER-00420-1
TEST_F(TestModelByIdentity, FindsAnEntityByItsIdentityOneJustDeclaredIncluded) {  // REQ-00360-1
  model.declare(declared("shop@cart::Cart"));
  ASSERT_NE(model.find("shop@cart::Cart"), nullptr);  // asked once: whatever it keeps is in place
  model.declare(declared("shop@cart::Item"));
  const Entity* item = model.find("shop@cart::Item");
  ASSERT_NE(item, nullptr);
  EXPECT_EQ(item, &model.entities().at("shop@cart::Item"));  // the entity it keeps, not a copy
  EXPECT_EQ(model.find("shop@cart::Order"), nullptr);
}

// @verifies VER-00421-1
TEST_F(TestModelByIdentity, ARenamedEntityIsFoundUnderItsNewIdentityOnly) {  // REQ-00361-1
  model.declare(declared("shop@cart::Cart"));
  ASSERT_NE(model.find("shop@cart::Cart"), nullptr);
  ASSERT_TRUE(model.rename("shop@cart::Cart", "shop@cart::Basket"));
  EXPECT_EQ(model.find("shop@cart::Cart"), nullptr);
  EXPECT_EQ(model.find("shop@cart::Basket"), &model.entities().at("shop@cart::Basket"));
}

// @verifies VER-00422-1
TEST_F(TestModelByIdentity, ACopyOfTheModelAnswersWithItsOwnEntities) {  // REQ-00362-1
  model.declare(declared("shop@cart::Cart"));
  ASSERT_NE(model.find("shop@cart::Cart"), nullptr);
  const Model copy = model;
  EXPECT_EQ(copy.find("shop@cart::Cart"), &copy.entities().at("shop@cart::Cart"));
  EXPECT_NE(copy.find("shop@cart::Cart"), model.find("shop@cart::Cart"));
}

// @verifies VER-00423-1
TEST_F(TestModelByIdentity, EntitiesAreReadInTheOrderOfTheirIdentities) {  // CST-00020-1
  for (const char* id : {"shop@cart::Item", "shop@cart::Cart", "shop@order::Order", "shop@cart::Basket"}) model.declare(declared(id));
  ASSERT_NE(model.find("shop@cart::Item"), nullptr);
  std::vector<std::string> read;
  for (const auto& pair : model.entities()) read.push_back(pair.first);
  EXPECT_EQ(read, (std::vector<std::string>{"shop@cart::Basket", "shop@cart::Cart", "shop@cart::Item", "shop@order::Order"}));
}

}  // namespace
