// @verifies VER-00441-1
#include <gtest/gtest.h>

#include <string>

#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::ds::model::Entity;
using drift::ds::model::Kind;
using drift::ds::model::Model;

Entity declared(Kind kind, const std::string& id, const std::string& scope) {
  Entity e;
  e.kind = kind;
  e.id = id;
  e.name = id.substr(id.find_last_of(":@") + 1);
  e.scope = scope;
  e.location = {"a.ds", 1, 1};
  return e;
}

/// The resolver walks a scope's levels once per scope and asks the model at each (DS-733, REQ-00381-1).
class TestResolverLevels : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  Model model{metamodel};
  void SetUp() override {
    model.declare(declared(Kind::Package, "shop", ""));
    model.declare(declared(Kind::Module, "shop@cart", "shop@"));
    model.declare(declared(Kind::Module, "shop@cart::lines", "shop@cart"));
    model.declare(declared(Kind::Class, "shop@cart::Item", "shop@cart"));
    model.declare(declared(Kind::Class, "shop@Money", "shop@"));
  }
};

TEST_F(TestResolverLevels, ANameResolvesFromTheInnermostLevelOutward) {
  const drift::ds::check::Resolver resolver(model);
  EXPECT_EQ(resolver.resolve("Item", "shop@cart::lines"), "shop@cart::Item");  // one level out
  EXPECT_EQ(resolver.resolve("Money", "shop@cart::lines"), "shop@Money");      // after the package's @, at once
  EXPECT_EQ(resolver.resolve("Item", "shop@cart::lines"), "shop@cart::Item");  // asked again: the same
}

TEST_F(TestResolverLevels, WhatTheModelDeclaresAfterAResolutionIsFoundByTheNext) {
  const drift::ds::check::Resolver resolver(model);
  EXPECT_EQ(resolver.resolve("Item", "shop@cart::lines"), "shop@cart::Item");
  model.declare(declared(Kind::Class, "shop@cart::lines::Item", "shop@cart::lines"));  // nearer, declared now
  EXPECT_EQ(resolver.resolve("Item", "shop@cart::lines"), "shop@cart::lines::Item");
}

}  // namespace
