// @verifies VER-01477-1
#include <gtest/gtest.h>

#include <string>

#include "drift/core/delta/Side.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/export/MatchHints.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// Two versions of one design written in ds, each parsed, bound and checked into its model, and the hints learnt from
/// both (REQ-01477-1): the class Cart renamed Basket, and the requirement it satisfies at its first revision, then at its
/// second.
class TestMatchHintsOfTwoVersions : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model before{metamodel};
  drift::ds::model::Model after{metamodel};
  drift::ds::exporter::MatchHints hints;

  static std::string design(const std::string& cart, const std::string& rev, const std::string& first = "") {
    return "package shop {\n  module store {\n"
           "    requirement REQ-00001-" +
           rev +
           " {\n      title: The cart shall total its lines\n    }\n"
           "    class " +
           cart + " {\n      @requirement REQ-00001-" + rev +
           "\n      + total() -> int\n    }\n"
           "    class Till {\n      + pay(x: int) -> int\n      + open() -> int\n      + close() -> int\n    }\n"
           "    sequence Till::pay {\n" +
           first + "      -> open()\n      -> close()\n    }\n  }\n}\n";
  }

  void checkInto(drift::ds::model::Model& model, const std::string& text) const {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("shop.ds", text));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  void SetUp() override {
    checkInto(before, design("Cart", "1"));
    checkInto(after, design("Basket", "2", "      -> close()\n"));  // a step put in front: the steps at m0, m1 move
    hints.add(before);
    hints.add(after);
  }
};

/// Each version's class is named as it was declared there, a revised requirement's two revisions share one lineage that
/// the class has none of, and the kinds a design is written in are each related to themselves (REQ-01477-1).
TEST_F(TestMatchHintsOfTwoVersions, NamesTheClassOfEachVersionAndGivesBothRevisionsOneLineage) {
  EXPECT_EQ(hints.name("shop@store::Cart", "class"), "Cart");
  EXPECT_EQ(hints.name("shop@store::Basket", "class"), "Basket");
  const std::string lineage = hints.lineage("REQ-00001-1", "requirement");
  EXPECT_FALSE(lineage.empty());
  EXPECT_EQ(hints.lineage("REQ-00001-2", "requirement"), lineage);
  EXPECT_EQ(hints.lineage("shop@store::Basket", "class"), "");
  for (const char* kind : {"class", "requirement", "method", "module", "package"}) EXPECT_TRUE(hints.related(kind, kind)) << kind;
  EXPECT_FALSE(hints.related("class", "requirement"));
}

/// A step is keyed by its place, so a step put in front gives a key both versions hold another name in each: the hints
/// name it as each version does, the version before never read in the after's name (DS-1089, REQ-01477-1); asked
/// without a side, the version after names it.
TEST_F(TestMatchHintsOfTwoVersions, NamesAStepKeyedByItsPlaceAsEachVersionDoes) {
  using drift::core::delta::Side;
  const std::string m0 = "shop@store::Till::pay::sequence::m0";
  EXPECT_EQ(hints.name(Side::Before, m0, "message"), "self.open");
  EXPECT_EQ(hints.name(Side::After, m0, "message"), "self.close");
  EXPECT_EQ(hints.name(m0, "message"), "self.close");
  EXPECT_EQ(hints.name(Side::Before, "shop@store::Cart", "class"), "Cart");
  EXPECT_EQ(hints.name(Side::After, "shop@store::Cart", "class"), "shop@store::Cart");  // not in the version after
  EXPECT_EQ(hints.lineage(Side::Before, "REQ-00001-1", "requirement"), hints.lineage(Side::After, "REQ-00001-2", "requirement"));
}

}  // namespace
