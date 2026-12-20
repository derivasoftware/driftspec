#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/scene/Vocabulary.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/Scene.hpp"
#include "drift/ds/scene/SceneWords.hpp"

namespace {

using drift::core::scene::Node;
using drift::core::scene::Role;
using drift::core::scene::SceneDocument;
using drift::core::scene::Vocabulary;

/// ds's scene declares its words to driftcore, gives each node its role and tags and each row its parts, and driftcore
/// composes each row's label as ds wrote it (REQ-01739-1, DS-1335).
class TestSceneWords : public ::testing::Test {
 protected:
  static SceneDocument sceneOf(const std::string& text) {
    const drift::ds::model::Metamodel metamodel;
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("m.ds", text);
    EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    return drift::ds::scene::Scene(model, metamodel).build();
  }

  static const Node& at(const SceneDocument& doc, const std::string& id) {
    for (const Node& n : doc.nodes)
      if (n.id == id) return n;
    static const Node none;
    ADD_FAILURE() << id << " is no node";
    return none;
  }

  static bool tagged(const Node& n, const std::string& tag) {
    return std::any_of(n.tags.begin(), n.tags.end(), [&](const drift::core::scene::Tag& t) { return t.name == tag; });
  }

  const std::string design = R"(package shop {
  module core {
    class IPayment {
      + ~IPayment()
      + abstract charge(amount: Money) -> bool
      + abstract name() -> std::string
    }
    class Channel {
      + abstract say(text: std::string) -> void
      + count() -> int
      - static made() -> int
    }
    dataclass Money {
      + cents: int
      + plus(other: Money) -> Money
    }
    enum Coin {
      Copper, Silver
    }
    function total(lines: std::vector<Money>) -> Money
    function reset()
  }
  interface cli {
    kind: cli
    operation pay() -> int {
      command: shop pay
    }
  }
}
)";
};

/// Every row carries its parts, and its label is the one driftcore composes from them with ds's notation, which is
/// what ds wrote before: visibility, name, a call's parameters by name, a return when it has one (REQ-01739-1).
TEST_F(TestSceneWords, EveryRowsLabelIsTheOneTheCoreComposesFromItsParts) {
  const SceneDocument doc = sceneOf(design);
  const Vocabulary words(doc);
  int rows = 0;
  for (const Node& n : doc.nodes) {
    if (n.kind != "row") continue;
    ++rows;
    ASSERT_TRUE(n.member.has_value()) << n.id;
    EXPECT_EQ(words.label(n), n.label) << n.id;
  }
  EXPECT_GE(rows, 10);
  EXPECT_EQ(at(doc, "shop@core::IPayment::charge").label, "+ charge(amount) → bool");
  EXPECT_EQ(at(doc, "shop@core::Money::cents").label, "+ cents: int");
  EXPECT_EQ(at(doc, "shop@core::Channel::made").label, "- made() → int");
  EXPECT_EQ(at(doc, "shop@core::total#sig").label, "total(lines) → Money");
  EXPECT_EQ(at(doc, "shop@core::reset#sig").label, "reset()");
  EXPECT_EQ(at(doc, "shop@core::Coin::Silver").label, "Silver");
  EXPECT_EQ(at(doc, "shop@cli::pay").label, "pay  ·  shop pay");
  const auto& params = at(doc, "shop@core::IPayment::charge").member->params;
  ASSERT_TRUE(params.has_value());
  EXPECT_EQ(*params, std::vector<std::string>{"amount"});
  EXPECT_FALSE(at(doc, "shop@core::Money::cents").member->params.has_value());
}

/// A class whose methods, constructors and destructors aside, are all abstract is a contract; one with some abstract
/// keeps its kind's role, type, and the tag abstract; the other boxes take their kind's role (REQ-01739-1).
TEST_F(TestSceneWords, AClassWhoseMethodsAreAllAbstractIsAContractAndOneWithSomeATypeTaggedAbstract) {
  const SceneDocument doc = sceneOf(design);
  const Vocabulary words(doc);
  EXPECT_EQ(words.role(at(doc, "shop@core::IPayment")), Role::Contract);
  EXPECT_EQ(words.role(at(doc, "shop@core::Channel")), Role::Type);
  EXPECT_TRUE(tagged(at(doc, "shop@core::Channel"), "abstract"));
  EXPECT_EQ(words.role(at(doc, "shop@core::Money")), Role::Value);
  EXPECT_EQ(words.role(at(doc, "shop@core::Coin")), Role::Value);
  EXPECT_EQ(words.role(at(doc, "shop@core::total")), Role::Function);
  EXPECT_EQ(words.role(at(doc, "shop@cli")), Role::Contract);
  EXPECT_EQ(words.role(at(doc, "shop@core")), Role::Container);
  EXPECT_EQ(words.role(at(doc, "shop")), Role::Container);
  EXPECT_EQ(words.role(at(doc, "shop@core::Money::cents")), Role::Member);
}

/// A member's flags and a class's derived stereotypes are its tags, none written in its label (REQ-01739-1).
TEST_F(TestSceneWords, AMembersFlagsAndAClassStereotypesAreItsTags) {
  const SceneDocument doc = sceneOf(design);
  EXPECT_TRUE(tagged(at(doc, "shop@core::IPayment::charge"), "abstract"));
  EXPECT_TRUE(tagged(at(doc, "shop@core::Channel::made"), "static"));
  EXPECT_TRUE(tagged(at(doc, "shop@core::Money"), "value"));
  EXPECT_FALSE(tagged(at(doc, "shop@core::Channel::count"), "abstract"));
  EXPECT_EQ(at(doc, "shop@core::IPayment::charge").label.find("abstract"), std::string::npos);
}

/// Every kind of the metamodel is declared with the category the metamodel gives it, so the scene's categories are
/// what they were, and the scene's own words beside them (REQ-01739-1).
TEST_F(TestSceneWords, EachKindIsDeclaredWithItsRoleAndTheMetamodelsCategory) {
  const drift::ds::model::Metamodel metamodel;
  const auto kinds = drift::ds::scene::SceneWords::kinds(metamodel);
  std::map<std::string, std::string> category;
  std::map<std::string, Role> role;
  for (const auto& k : kinds) category[k.name] = k.category, role[k.name] = k.role;
  for (const auto& k : metamodel.kinds())
    EXPECT_EQ(category[metamodel.nameOf(k.kind)], drift::ds::model::Metamodel::categoryName(k.category)) << metamodel.nameOf(k.kind);
  EXPECT_EQ(role["interface"], Role::Contract);
  EXPECT_EQ(role["function"], Role::Function);
  EXPECT_EQ(role["dataclass"], Role::Value);
  EXPECT_EQ(category["dataclass"], "");
  EXPECT_NO_THROW(Vocabulary{drift::ds::scene::SceneWords::declared(metamodel)});
}

}  // namespace
