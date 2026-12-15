#include <gtest/gtest.h>

#include <set>
#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/ModelPattern.hpp"

namespace {

/// One pattern of a diagram, read once and asked of each entity (DS-212, DS-385), over a store that holds a
/// requirement, a template and a class with a member, and beside it a till and the stores, whose name starts with the
/// store's.
class TestModelPattern : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("shop.ds",
                                       "package shop {\n"
                                       "  module store {\n"
                                       "    requirement REQ-00001-1: The store shall keep its stock\n"
                                       "    class Item { + price: int }\n"
                                       "    class Stock {\n"
                                       "      + take(n: int) -> Item\n"
                                       "    }\n"
                                       "    class Shelf<T> { }\n"
                                       "    class Shelves { }\n"
                                       "  }\n"
                                       "  module stores {\n"
                                       "    class Crate { }\n"
                                       "  }\n"
                                       "  module till {\n"
                                       "    class Till { }\n"
                                       "  }\n"
                                       "}\n");
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  /// Whether the pattern written `text` takes the entity `id`; an entity the model does not hold is a failure.
  bool takes(const std::string& text, const std::string& id) const {
    const drift::ds::model::Entity* entity = model.find(id);
    EXPECT_NE(entity, nullptr) << id;
    return entity && drift::ds::query::ModelPattern(model, text).takes(*entity);
  }
};

TEST_F(TestModelPattern, AnIdentityTakesWhatItNamesAndNothingElse) {
  EXPECT_TRUE(takes("shop@store::Item", "shop@store::Item"));
  EXPECT_FALSE(takes("shop@store::Item", "shop@store::Stock"));
  EXPECT_FALSE(takes("shop@store::Stock", "shop@store::Stock::take"));  // a class named is no scope: its members stay out
  EXPECT_FALSE(takes("shop@store::Ite", "shop@store::Item"));           // a part of a name is no name
  EXPECT_FALSE(takes("shop@nowhere", "shop@store::Item"));              // what nothing declares takes nothing
}

TEST_F(TestModelPattern, APrefixTakesWhatStartsWithItInItsIdentityOrItsScope) {
  EXPECT_TRUE(takes("shop@store::It*", "shop@store::Item"));
  EXPECT_FALSE(takes("shop@store::It*", "shop@store::Stock"));
  EXPECT_TRUE(takes("shop@store::Stock*", "shop@store::Stock::take"));  // over the identity
  EXPECT_TRUE(takes("shop@sto*", "REQ-00001-1"));                       // over the scope: written in shop@store
  EXPECT_FALSE(takes("shop@store::*", "shop@till::Till"));
  EXPECT_TRUE(takes("*", "shop@till::Till"));  // nothing before the * takes everything
}

TEST_F(TestModelPattern, APrefixEndingInAModulesSeparatorTakesWhatTheModuleHoldsItsArtefactsToo) {
  EXPECT_TRUE(takes("shop@store::*", "shop@store::Item"));
  EXPECT_TRUE(takes("shop@store::*", "shop@store::Stock::take"));
  EXPECT_TRUE(takes("shop@store::*", "REQ-00001-1"));  // named by no prefix of its own, written in the module
  EXPECT_FALSE(takes("shop@till::*", "REQ-00001-1"));
}

TEST_F(TestModelPattern, AModuleNamedAsSuchTakesItselfAndWhatItHoldsAtAnyDepth) {
  EXPECT_TRUE(takes("shop@store", "shop@store"));
  EXPECT_TRUE(takes("shop@store", "shop@store::Item"));
  EXPECT_TRUE(takes("shop@store", "shop@store::Stock::take"));
  EXPECT_TRUE(takes("shop@store", "REQ-00001-1"));
  EXPECT_FALSE(takes("shop@store", "shop@till::Till"));
  EXPECT_FALSE(takes("shop@store", "shop@till"));
}

TEST_F(TestModelPattern, ATemplateWrittenWithoutItsArityTakesTheTemplateAndNoOtherName) {  // Shelf<T> is Shelf<1>
  EXPECT_TRUE(takes("shop@store::Shelf", "shop@store::Shelf<1>"));
  EXPECT_FALSE(takes("shop@store::Shelf", "shop@store::Shelves"));     // a longer name is another name
  EXPECT_FALSE(takes("shop@store::Shel", "shop@store::Shelf<1>"));     // and so is a shorter one
  EXPECT_TRUE(takes("shop@store::Shelf<1>", "shop@store::Shelf<1>"));  // with its arity, its identity
}

TEST_F(TestModelPattern, ReadOnceItTakesAsManyEntitiesAsItIsAskedOf) {
  const drift::ds::query::ModelPattern pattern(model, "shop@store");
  int taken = 0;
  for (const auto& pair : model.entities()) taken += pattern.takes(pair.second) ? 1 : 0;
  int held = 0;  // what the module is, and what is written in it at any depth
  for (const auto& pair : model.entities())
    held += pair.first == "shop@store" || pair.second.scope == "shop@store" || pair.second.scope.rfind("shop@store::", 0) == 0;
  EXPECT_EQ(taken, held);
  EXPECT_GT(taken, 5);
}

/// What a pattern finds through the indexes is what a pass over the whole model finds it takes, for every way a pattern
/// is written: an identity, a template without its arity, a module, and a prefix over an identity or a scope, the
/// requirement among them, whose identity does not start with its scope (DS-931).
TEST_F(TestModelPattern, ThroughTheIndexesAPatternTakesWhatAPassOverTheModelFinds) {
  for (const char* text : {"shop@store::Item", "shop@store::Shelf", "shop@store", "shop@store::*", "shop@store*", "shop@*", "shop@st*",
                           "shop@store::Stock::*", "shop@nowhere", "shop@nowhere::*", "REQ-00001-1", "*"}) {
    const drift::ds::query::ModelPattern pattern(model, text);
    std::set<std::string> everyEntity;
    for (const auto& pair : model.entities())
      if (pattern.takes(pair.second)) everyEntity.insert(pair.first);
    std::set<std::string> found;
    for (const drift::ds::model::Entity* e : pattern.candidates(model))
      if (pattern.takes(*e)) found.insert(e->id);
    EXPECT_EQ(found, everyEntity) << text;
  }
  EXPECT_TRUE(drift::ds::query::ModelPattern(model, "shop@store::*").takes(*model.find("REQ-00001-1")));  // by its scope
}

/// A module's pattern, and a prefix ending in ::, look in that module only: a module whose name starts with its name
/// (shop@stores beside shop@store, m10 beside m1) is not read for it, so a diagram per module costs what its module
/// holds, not what every module named like it holds (DS-931).
TEST_F(TestModelPattern, AModulesPatternLooksOnlyInsideItsModule) {
  for (const char* text : {"shop@store", "shop@store::*"})
    for (const drift::ds::model::Entity* e : drift::ds::query::ModelPattern(model, text).candidates(model))
      EXPECT_EQ(e->id.find("shop@stores"), std::string::npos) << text << " reads " << e->id;
}

}  // namespace
