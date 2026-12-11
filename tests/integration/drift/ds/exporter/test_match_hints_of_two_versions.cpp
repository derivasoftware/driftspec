#include <gtest/gtest.h>

#include <string>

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

  static std::string design(const std::string& cart, const std::string& rev) {
    return "package shop {\n  module store {\n"
           "    requirement REQ-00001-" +
           rev +
           " {\n      title: The cart shall total its lines\n    }\n"
           "    class " +
           cart + " {\n      @requirement REQ-00001-" + rev + "\n      + total() -> int\n    }\n  }\n}\n";
  }

  void checkInto(drift::ds::model::Model& model, const std::string& text) const {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("shop.ds", text));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  void SetUp() override {
    checkInto(before, design("Cart", "1"));
    checkInto(after, design("Basket", "2"));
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

}  // namespace
