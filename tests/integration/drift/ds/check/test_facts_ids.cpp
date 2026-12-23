// @verifies VER-00710-1
#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/rules/Solver.hpp"
#include "drift/core/rules/Variables.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::ds::check::Facts;
using drift::ds::model::Kind;
using Names = std::vector<std::string>;
using Pairs = std::vector<std::pair<std::string, std::string>>;

/// The facts over ids, read from a model that met its names out of their order (DS-765).
class TestFactsIds : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  const std::string a = "p@m::A", b = "p@m::B", z = "p@m::Z";

  void SetUp() override {
    declare(Kind::Package, "p", "");
    declare(Kind::Module, "p@m", "p");
    for (const std::string& id : {z, b, a}) declare(Kind::Class, id, "p@m");
    inherits(z, b);
    inherits(z, a);
    inherits(a, b);
  }
  void declare(Kind kind, const std::string& id, const std::string& scope, bool expected = false) {
    drift::ds::model::Entity e;
    e.kind = kind;
    e.id = id;
    e.name = id;
    e.scope = scope;
    e.expected = expected;
    model.declare(e);
    if (!scope.empty()) model.relate({"contains", scope, id, {}, ""});
  }
  void inherits(const std::string& from, const std::string& to) { model.relate({"inherits", from, to, {}, ""}); }

  static Names targets(const Facts& facts, const std::string& from) {
    Names out;
    facts.eachTarget(facts.relationIndex("inherits"), &from, [&out](const std::string* to) { return out.push_back(*to), true; });
    return out;
  }
  static Names sources(const Facts& facts, const std::string& to) {
    Names out;
    facts.eachSource(facts.relationIndex("inherits"), &to, [&out](const std::string* from) { return out.push_back(*from), true; });
    return out;
  }
  static Pairs pairs(const Facts& facts) {
    Pairs out;
    facts.eachPair(facts.relationIndex("inherits"),
                   [&out](const std::string* from, const std::string* to) { return out.emplace_back(*from, *to), true; });
    return out;
  }
  static Names members(const Facts& facts) {
    Names out;
    for (const std::string* name : facts.ofKind("class")) out.push_back(*name);
    return out;
  }
};

TEST_F(TestFactsIds, IdsSortAsTheNamesDo) {  // CST-00710-1
  Facts facts(model, metamodel);
  facts.index();
  EXPECT_LT(facts.idOf(&a), facts.idOf(&b));
  EXPECT_LT(facts.idOf(&b), facts.idOf(&z));
  EXPECT_EQ(members(facts), (Names{a, b, z}));
  EXPECT_TRUE(facts.same(&a, facts.ofKind("class")[0]));
  EXPECT_FALSE(facts.same(facts.ofKind("class")[0], facts.ofKind("class")[1]));
}

// @verifies VER-00711-1
TEST_F(TestFactsIds, ARelationIsAnsweredFromEitherEndAsStated) {  // REQ-00711-1
  Facts facts(model, metamodel);
  facts.index();
  EXPECT_EQ(targets(facts, z), (Names{b, a}));
  EXPECT_EQ(sources(facts, b), (Names{z, a}));
}

// @verifies VER-00715-1
TEST_F(TestFactsIds, ARelationWalkedFromNeitherEndComesBySourceInNameOrder) {  // REQ-00715-1
  Facts facts(model, metamodel);
  facts.index();
  EXPECT_EQ(pairs(facts), (Pairs{{a, b}, {z, b}, {z, a}}));
  int met = 0;
  EXPECT_FALSE(facts.eachPair(facts.relationIndex("inherits"), [&met](const std::string*, const std::string*) { return ++met, false; }));
  EXPECT_EQ(met, 1);  // a visit that returns false is the last
}

// @verifies VER-00714-1
TEST_F(TestFactsIds, TheHolderOfWhatTwoBoxesHoldIsTheIndexsAnswer) {  // REQ-00714-1
  declare(Kind::Module, "p@a", "p");
  declare(Kind::Module, "p@z", "p");
  model.relate({"contains", "p@a", a, {}, ""});
  model.relate({"contains", "p@z", a, {}, ""});
  Facts facts(model, metamodel);
  facts.index();
  for (const std::string& id : Names{a, "p@a", "p@z", "p@m", "p"}) {
    const std::string* up = facts.parentOf(&id);
    EXPECT_EQ(up ? *up : "", model.index().parent(id)) << id;
    Names held;
    facts.eachChild(&id, [&held](const std::string* child) { return held.push_back(*child), true; });
    EXPECT_EQ(held, model.index().children(id)) << id;
  }
}

// @verifies VER-00712-1
TEST_F(TestFactsIds, OnlyADeclaredEntityIsOfItsKind) {  // REQ-00712-1
  declare(Kind::Class, "p@m::Expected", "p@m", true);
  inherits(a, "p@m::Nobody");
  Facts facts(model, metamodel);
  facts.index();
  EXPECT_TRUE(facts.isOfKind(a, "class"));
  EXPECT_FALSE(facts.isOfKind(a, "module"));
  for (const std::string id : {"p@m::Expected", "p@m::Nobody", "nothing"}) EXPECT_FALSE(facts.isOfKind(id, "class")) << id;
}

// @verifies VER-00713-1
TEST_F(TestFactsIds, AnEndNoEntityDeclaresTakesItsPlaceAmongTheNames) {  // REQ-00713-1
  const std::string first = "a-first", aa = "p@m::AA";
  inherits(a, aa);
  inherits(first, a);
  Facts facts(model, metamodel);
  facts.index();
  EXPECT_EQ(facts.idOf(&first), 0u);
  EXPECT_LT(facts.idOf(&a), facts.idOf(&aa));
  EXPECT_LT(facts.idOf(&aa), facts.idOf(&b));
  EXPECT_EQ(targets(facts, a), (Names{b, aa}));
  EXPECT_EQ(members(facts), (Names{a, b, z}));
}

TEST_F(TestFactsIds, ANameMetManyTimesIsKeptOnce) {  // CST-00710-1
  const std::string other = "p@m::Other";            // no entity declares it
  for (const std::string& from : {a, b, z}) inherits(from, other);
  Facts facts(model, metamodel);
  facts.index();
  EXPECT_EQ(facts.idOf(&a) + 1, facts.idOf(&b));  // B and Other end several pairs, and take one place each
  EXPECT_EQ(facts.idOf(&b) + 1, facts.idOf(&other));
  EXPECT_EQ(facts.idOf(&other) + 1, facts.idOf(&z));
}

// @verifies VER-00716-1
TEST_F(TestFactsIds, TheFactsAreReadOnceAndTheirNamesStay) {  // CST-00716-1
  Facts facts(model, metamodel);
  facts.index();
  const std::string* first = facts.ofKind("class")[0];
  EXPECT_THROW(facts.index(), std::logic_error);
  EXPECT_EQ(facts.ofKind("class")[0], first);
  EXPECT_EQ(*first, a);
  const drift::ds::model::Model nothing{metamodel};
  Facts empty(nothing, metamodel);
  empty.index();
  EXPECT_THROW(empty.index(), std::logic_error);
}

// @verifies VER-00717-1
TEST_F(TestFactsIds, ABoxCountsWhatItHoldsAtAnyDepth) {  // REQ-00717-1
  declare(Kind::Module, "p@n", "p");
  Facts facts(model, metamodel);
  facts.index();
  const std::string p = "p", m = "p@m", n = "p@n", nothing = "nothing";
  EXPECT_EQ(facts.heldCount(&m), 3u);  // A, B and Z
  EXPECT_EQ(facts.heldCount(&p), 5u);  // the two modules and the three classes
  for (const std::string& id : {a, n, nothing}) EXPECT_EQ(facts.heldCount(&id), 0u) << id;
}

// @verifies VER-00717-1
TEST_F(TestFactsIds, WhatTwoBoxesHoldIsWalkedFromBothAndALoopOfBoxesEndsTheCount) {  // REQ-00717-1
  declare(Kind::Module, "p@n", "p");
  model.relate({"contains", "p@n", a, {}, ""});
  Facts facts(model, metamodel);
  facts.index();
  const std::string p = "p", m = "p@m", n = "p@n";
  std::uint32_t walked = 0;
  for (const std::string& box : {m, n}) facts.eachChild(&box, [&walked](const std::string*) { return ++walked, true; });
  EXPECT_EQ(facts.heldCount(&p), 2 + walked);  // the modules, and each step of walking them

  drift::ds::model::Model looped{metamodel};
  for (const std::string id : {"x", "y"}) {
    drift::ds::model::Entity e;
    e.kind = Kind::Module;
    e.id = e.name = id;
    looped.declare(e);
  }
  looped.relate({"contains", "x", "y", {}, ""});
  looped.relate({"contains", "y", "x", {}, ""});
  Facts loop(looped, metamodel);
  loop.index();  // it ends
  const std::string x = "x";
  EXPECT_LE(loop.heldCount(&x), 2u);
}

/// The small box is walked first: the answers come in the order the box holds them, where the wider relation's pairs
/// would come by name (REQ-00718-1).
// @verifies VER-00718-1
TEST_F(TestFactsIds, AKnownBoxSmallerThanARelationIsWalkedFirst) {
  for (int i = 0; i < 9; ++i) {
    declare(Kind::Class, "p@w" + std::to_string(i), "p");
    inherits("p@w" + std::to_string(i), a);
  }
  drift::core::rules::Formula formula;
  const auto literal = [](drift::core::rules::LiteralForm form, const std::string& name, const std::string& second) {
    drift::core::rules::Literal l;
    l.form = form;
    l.name = name;
    for (const std::string& v : {std::string("x"), second}) {
      drift::core::rules::Term t;
      t.kind = drift::core::rules::TermKind::Variable;
      t.text = v;
      l.terms.push_back(t);
    }
    return l;
  };
  formula.where = {literal(drift::core::rules::LiteralForm::Relation, "inherits", "y"),
                   literal(drift::core::rules::LiteralForm::In, "in", "s")};
  Facts facts(model, metamodel);
  facts.index();
  const drift::core::rules::Variables variables(formula);
  const std::string m = "p@m";
  std::vector<const std::string*> bound(variables.size(), nullptr);
  bound[static_cast<std::size_t>(variables.slotOf("s"))] = &m;
  Names found;
  for (const auto& answer : drift::core::rules::Solver<Facts>(facts, "message").solve("r", formula.where, variables, bound, false, true))
    found.push_back(*answer[static_cast<std::size_t>(variables.slotOf("x"))]);
  EXPECT_EQ(found, (Names{z, z, a}));  // as the module holds them; the pairs would come a first
}

// @verifies VER-00726-1
TEST_F(TestFactsIds, ATupleOfADefinitionIsKeptOnceAsTheFactsOwnNames) {  // REQ-00726-1
  Facts facts(model, metamodel);
  facts.index();
  const std::string copyOfA = a, copyOfZ = z, other = "p@m::Other", copyOfOther = other;
  EXPECT_TRUE(facts.derive("p@m::d", {&copyOfZ}));
  EXPECT_TRUE(facts.derive("p@m::d", {&other}));
  EXPECT_TRUE(facts.derive("p@m::d", {&copyOfA}));
  EXPECT_FALSE(facts.derive("p@m::d", {&a}));            // the same text from another place
  EXPECT_FALSE(facts.derive("p@m::d", {&copyOfOther}));  // a text that is no name of the model too
  const drift::core::rules::Extension& held = *facts.derived("p@m::d");
  ASSERT_EQ(held.size(), 3u);
  EXPECT_EQ(held.row(0)[0], facts.ofKind("class")[0]);  // the facts' own name, not a copy
  EXPECT_NE(held.row(1)[0], &other);                    // nor the caller's text, which may go
}

// @verifies VER-00727-1
TEST_F(TestFactsIds, TheTuplesOfADefinitionComeInTheOrderOfTheNames) {  // REQ-00727-1
  Facts facts(model, metamodel);
  facts.index();
  const std::string other = "p@m::Other";  // no name of the model, between B and Z
  for (const std::string* name : {&z, &other, &a, &b}) facts.derive("p@m::d", {name});
  const drift::core::rules::Extension& held = *facts.derived("p@m::d");
  Names listed;
  for (std::size_t k = 0; k < held.size(); ++k) listed.push_back(*held.row(k)[0]);
  EXPECT_EQ(listed, (Names{a, b, other, z}));
}

}  // namespace
