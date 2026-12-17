#include <gtest/gtest.h>

#include <stdexcept>

#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::ds::model::Entity;
using drift::ds::model::Kind;
using drift::ds::model::Model;
using drift::ds::model::Relation;

Entity entity(Kind kind, const std::string& id, const std::string& scope = "", bool expected = false) {
  Entity e;
  e.kind = kind;
  e.id = id;
  e.name = id;
  e.scope = scope;
  e.expected = expected;
  return e;
}

std::vector<std::string> ends(const std::vector<Relation>& relations, bool to) {
  std::vector<std::string> out;
  for (const auto& r : relations) out.push_back(r.kind + " " + (to ? r.to : r.from));
  return out;
}

/// The questions the model answers by identity, with no pass over it (REQ-00001-1, DS-171).
class TestIndex : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  Model model{metamodel};

  void SetUp() override {
    model.declare(entity(Kind::Package, "p"));
    model.declare(entity(Kind::Module, "p@m", "p@"));
    model.declare(entity(Kind::Class, "p@m::A", "p@m"));
    model.declare(entity(Kind::Class, "p@m::B", "p@m"));
    model.declare(entity(Kind::Method, "p@m::A::run", "p@m::A"));
    model.relate({"contains", "p", "p@m", {}, ""});
    model.relate({"inherits", "p@m::B", "p@m::A", {}, ""});
    model.relate({"uses", "p@m::A::run", "p@m::B", {}, ""});
    model.relate({"uses", "p@m::B", "p@m::A", {}, ""});
  }
};

TEST_F(TestIndex, WhatLeavesAndWhatReachesAnEntityComeInTheOrderStated) {
  const std::vector<std::string> leaves = {"inherits p@m::A", "uses p@m::A"};
  EXPECT_EQ(ends(model.index().from("p@m::B"), true), leaves);
  const std::vector<std::string> reaches = {"inherits p@m::B", "uses p@m::B"};
  EXPECT_EQ(ends(model.index().to("p@m::A"), false), reaches);
  EXPECT_TRUE(model.index().from("p@m::Nobody").empty());
}

TEST_F(TestIndex, WhatLeavesAnEntityIsReadInPlaceAsFromAnswersIt) {
  // the same relations, in the same order, as the copy `from` hands out, read where the model keeps them (DS-1230)
  for (const std::string id : {"p@m::A", "p@m::B", "p@m::A::run", "p@m::Nobody"}) {
    std::vector<Relation> walked;
    std::vector<const Relation*> where;
    model.index().visitFrom(id, [&](const Relation& r) {
      walked.push_back(r);
      where.push_back(&r);
    });
    EXPECT_EQ(ends(walked, true), ends(model.index().from(id), true)) << id;
    for (const Relation* r : where) EXPECT_EQ(r->from, id);
  }
}

// What a range read in place yields, as `ends` reads a copy: the kind and the other end of each, in the order walked;
// each one where the model keeps it.
std::vector<std::string> walked(const drift::ds::model::RelationRange& range, bool to, const Model& model) {
  std::vector<std::string> out;
  for (const Relation& r : range) {
    out.push_back(r.kind + " " + (to ? r.to : r.from));
    bool inPlace = false;
    model.index().visitAll([&](const Relation& kept) { inPlace = inPlace || &kept == &r; });
    EXPECT_TRUE(inPlace) << r.kind << " " << r.from << " " << r.to;
  }
  return out;
}

TEST_F(TestIndex, EveryRangeAnswersAsItsCopyInPlace) {
  // DS-1258: the same relations, in the same order, as each copy hands out, read where the model keeps them
  model.relate({"uses", "p@m::B", "p@m::B", {}, ""});
  const auto& index = model.index();
  for (const std::string id : {"p@m::A", "p@m::B", "p@m::A::run", "p", "p@m::Nobody"}) {
    EXPECT_EQ(walked(index.relationsFrom(id), true, model), ends(index.from(id), true)) << id;
    EXPECT_EQ(walked(index.relationsTo(id), false, model), ends(index.to(id), false)) << id;
    for (const std::string kind : {"uses", "inherits", "contains", "owns"}) {
      EXPECT_EQ(walked(index.relationsFromOfKind(id, kind), true, model), ends(index.fromOfKind(id, kind), true)) << id << kind;
      EXPECT_EQ(walked(index.relationsToOfKind(id, kind), false, model), ends(index.toOfKind(id, kind), false)) << id << kind;
    }
  }
  for (const std::string kind : {"uses", "inherits", "contains", "owns"})
    EXPECT_EQ(walked(index.relationsOfKind(kind), true, model), ends(index.ofKind(kind), true)) << kind;
  const std::vector<std::vector<std::string>> sets = {{"uses", "inherits"}, {"inherits", "uses"}, {"owns"}, {}, {"contains", "uses"}};
  for (const auto& kinds : sets) EXPECT_EQ(walked(index.relationsOfKinds(kinds), true, model), ends(index.ofKinds(kinds), true));
}

TEST_F(TestIndex, ARangeIsEmptyWhenItHoldsNothingOfItsKind) {
  EXPECT_FALSE(model.index().relationsFromOfKind("p@m::B", "uses").empty());
  EXPECT_TRUE(model.index().relationsFromOfKind("p@m::B", "owns").empty());  // relations leave it, none of that kind
  EXPECT_TRUE(model.index().relationsFrom("p@m::Nobody").empty());
  EXPECT_TRUE(model.index().relationsOfKinds({}).empty());
}

TEST_F(TestIndex, ARangeMadeFromATemporaryKindWalksSoundly) {
  // the kind is the range's own copy: the temporary it was made from is gone before the loop's first step
  std::vector<std::string> seen;
  for (const Relation& r : model.index().relationsFromOfKind(std::string("p@m::B"), std::string("uses"))) seen.push_back(r.to);
  EXPECT_EQ(seen, std::vector<std::string>{"p@m::A"});
  seen.clear();
  for (const Relation& r : model.index().relationsOfKinds(std::vector<std::string>{"inherits", "uses"})) seen.push_back(r.from);
  EXPECT_EQ(seen, (std::vector<std::string>{"p@m::B", "p@m::A::run", "p@m::B"}));
}

TEST_F(TestIndex, ARangeMovedKeepsWhatItHolds) {
  drift::ds::model::RelationRange merged = model.index().relationsOfKinds({"uses", "inherits"});
  drift::ds::model::RelationRange moved(std::move(merged));
  EXPECT_EQ(walked(moved, true, model), ends(model.index().ofKinds({"uses", "inherits"}), true));
  drift::ds::model::RelationRange filtered(model.index().relationsFromOfKind("p@m::B", "uses"));
  EXPECT_EQ(walked(filtered, true, model), (std::vector<std::string>{"uses p@m::A"}));
}

#ifndef NDEBUG
TEST_F(TestIndex, ARangeReadAfterTheModelChangedItsRelationsFailsInADebugBuild) {
  // DS-1258: valid while the model is not changed; a debug build turns a walk across a change into a failure
  const auto range = model.index().relationsFrom("p@m::B");
  model.relate({"uses", "p@m::B", "p@m::B", {}, ""});
  EXPECT_THROW((void)*range.begin(), std::logic_error);
}

TEST_F(TestIndex, AKindedRangeReadAfterTheModelChangedItsRelationsFailsInADebugBuild) {
  // the kind is read from each relation while stepping: begin and ++ are refused too, not only the read
  const auto range = model.index().relationsFromOfKind("p@m::B", "uses");
  model.relate({"uses", "p@m::B", "p@m::B", {}, ""});
  EXPECT_THROW((void)range.begin(), std::logic_error);
  const auto inherits = model.index().relationsFromOfKind("p@m::B", "inherits");  // B: inherits, then uses
  auto it = inherits.begin();                                                     // on the inherits
  model.relate({"uses", "p@m::A", "p@m::A", {}, ""});
  EXPECT_THROW(++it, std::logic_error);  // stepping reads the uses' kind
}
#endif

TEST_F(TestIndex, ARangeMadeAfterAChangeReadsTheModelAsItIs) {
  model.relate({"uses", "p@m::B", "p@m::B", {}, ""});
  model.orderRelations();
  std::vector<std::string> seen;
  for (const Relation& r : model.index().relationsFrom("p@m::B")) seen.push_back(r.kind + " " + r.to);
  EXPECT_EQ(seen, ends(model.index().from("p@m::B"), true));
}

TEST_F(TestIndex, EveryRelationOfAKindComesInTheOrderStated) {
  const std::vector<std::string> uses = {"uses p@m::B", "uses p@m::A"};
  EXPECT_EQ(ends(model.index().ofKind("uses"), true), uses);
  EXPECT_TRUE(model.index().ofKind("owns").empty());
}

TEST_F(TestIndex, WhatTouchesAnEntityComesOnceInTheOrderStated) {
  model.relate({"uses", "p@m::B", "p@m::B", {}, ""});  // from an entity to itself: once
  std::vector<std::string> ends;
  for (const auto& r : model.index().touching("p@m::B")) ends.push_back(r.kind + " " + r.from + " " + r.to);
  const std::vector<std::string> expected = {"inherits p@m::B p@m::A", "uses p@m::A::run p@m::B", "uses p@m::B p@m::A",
                                             "uses p@m::B p@m::B"};
  EXPECT_EQ(ends, expected);
  EXPECT_TRUE(model.index().touching("p@m::Nobody").empty());
}

TEST_F(TestIndex, SeveralKindsAndTheWholeListComeInTheOrderStated) {
  const std::vector<std::string> kinds = {"contains p@m", "inherits p@m::A", "uses p@m::B", "uses p@m::A"};
  EXPECT_EQ(ends(model.index().ofKinds({"uses", "inherits", "contains"}), true), kinds);  // the order asked does not matter
  EXPECT_EQ(ends(model.index().all(), true), kinds);
  EXPECT_EQ(model.index().count(), 4u);
  EXPECT_TRUE(model.index().ofKinds({"owns", "refs"}).empty());
}

TEST_F(TestIndex, AnAnswerIsACopyThatALaterChangeLeavesAsItWas) {
  const std::vector<Relation> held = model.index().all();
  for (int i = 0; i < 1000; ++i) model.relate({"uses", "p@m::A", "p@m::B", {}, ""});  // the list grows, and moves
  ASSERT_EQ(held.size(), 4u);
  EXPECT_EQ(held[1].kind, "inherits");
  EXPECT_EQ(held[3].to, "p@m::A");
  EXPECT_EQ(model.index().count(), 1004u);
}

TEST_F(TestIndex, ARelationStatedLaterIsAnsweredAtOnce) {
  model.relate({"uses", "p@m::B", "p@m::A::run", {}, ""});
  EXPECT_EQ(model.index().from("p@m::B").size(), 3u);
  EXPECT_EQ(model.index().to("p@m::A::run").size(), 1u);
}

TEST_F(TestIndex, AScopeNamesWhatItDeclaresExpectedOnesIncluded) {
  model.declare(entity(Kind::Class, "p@m::Later", "p@m", true));
  const std::vector<std::string> members = {"p@m::A", "p@m::B", "p@m::Later"};
  EXPECT_EQ(model.index().members("p@m"), members);
  EXPECT_EQ(model.index().members("p@m::A"), std::vector<std::string>{"p@m::A::run"});
  EXPECT_TRUE(model.index().members("p@none").empty());
}

TEST_F(TestIndex, AnExpectedNodeThatIsDeclaredMovesToTheScopeOfItsDeclaration) {
  model.declare(entity(Kind::Class, "p@m::C", "p@", true));  // referenced from the package
  model.declare(entity(Kind::Class, "p@m::C", "p@m"));       // declared in the module
  EXPECT_TRUE(model.index().members("p@").size() == 1u);     // the module only
  EXPECT_EQ(model.index().members("p@m").back(), "p@m::C");
}

TEST_F(TestIndex, OnlyTheRelationsOfOneKindAreAnsweredInTheOrderStated) {
  // DS-345: a reader that wants one kind gets only those, copied, not every relation to filter
  Model m{metamodel};
  m.relate({"inherits", "a", "b", {}, ""});
  m.relate({"owns", "a", "c", {}, ""});
  m.relate({"inherits", "a", "d", {}, ""});
  m.relate({"inherits", "e", "b", {}, ""});
  EXPECT_EQ(ends(m.index().fromOfKind("a", "inherits"), true), (std::vector<std::string>{"inherits b", "inherits d"}));
  EXPECT_EQ(ends(m.index().toOfKind("b", "inherits"), false), (std::vector<std::string>{"inherits a", "inherits e"}));
  EXPECT_TRUE(m.index().fromOfKind("a", "uses").empty());
  EXPECT_TRUE(m.index().toOfKind("nobody", "inherits").empty());
}

TEST_F(TestIndex, TheDeclaredClassesOfANameAreKeptByPackageThroughARename) {
  // DS-336: what the resolver asks of a bare name, kept in step with declare and rename
  Model m{metamodel};
  Entity plan = entity(Kind::Class, "p@a::Plan", "p@a");
  plan.name = "Plan";
  m.declare(plan);
  Entity other = entity(Kind::Class, "q@a::Plan", "q@a");
  other.name = "Plan";
  m.declare(other);
  EXPECT_EQ(m.index().named("p@", "Plan"), (std::vector<std::string>{"p@a::Plan"}));
  EXPECT_TRUE(m.index().named("p@", "Nobody").empty());
  ASSERT_TRUE(m.rename("p@a::Plan", "p@a::Plan2"));
  EXPECT_EQ(m.index().named("p@", "Plan"), (std::vector<std::string>{"p@a::Plan2"}));  // the entity keeps its name
}

TEST_F(TestIndex, WhatHoldsWhatIsATreeFromContainsAndThenFromTheScope) {
  EXPECT_EQ(model.index().parent("p@m"), "p");       // the contains relation
  EXPECT_EQ(model.index().parent("p@m::A"), "p@m");  // its scope, declared
  EXPECT_EQ(model.index().parent("p@m::A::run"), "p@m::A");
  EXPECT_EQ(model.index().parent("p"), "");
  const std::vector<std::string> held = {"p@m::A", "p@m::B"};
  EXPECT_EQ(model.index().children("p@m"), held);
}

TEST_F(TestIndex, ALinkThatWouldCloseACycleIsLeftOutOfTheTree) {
  model.relate({"contains", "p@m", "p", {}, ""});  // a half-bound model: m holds p, p holds m
  EXPECT_EQ(model.index().parent("p@m"), "p");
  EXPECT_EQ(model.index().parent("p"), "");
}

TEST_F(TestIndex, ALongerCycleIsLeftOutAndEveryWalkUpEnds) {
  // DS-1236: no walk carries a guard against cycles; the tree never takes the link that would close one
  model.declare(entity(Kind::Package, "q"));
  model.declare(entity(Kind::Package, "r"));
  model.relate({"contains", "p", "q", {}, ""});
  model.relate({"contains", "q", "r", {}, ""});
  model.relate({"contains", "r", "p", {}, ""});  // r holds p would close p > q > r > p
  EXPECT_EQ(model.index().parent("r"), "q");
  EXPECT_EQ(model.index().parent("p"), "");
  EXPECT_EQ(model.index().holders("r"), (std::vector<std::string>{"q", "p"}));
  EXPECT_TRUE(model.index().descends("p@m::A::run", "p"));
  EXPECT_FALSE(model.index().descends("p", "r"));
}

TEST_F(TestIndex, RelationsPutInOrderMoveTheTreeWhenTheContainsChangeTheirOrder) {
  // DS-1236: the first contains of a box holds it; ordering by source puts "a" before "z", so "a" holds it now
  model.declare(entity(Kind::Package, "z"));
  model.declare(entity(Kind::Package, "a"));
  model.declare(entity(Kind::Class, "x"));
  model.relate({"contains", "z", "x", {}, ""});
  model.relate({"contains", "a", "x", {}, ""});
  EXPECT_EQ(model.index().parent("x"), "z");  // asked before the order: the tree is built
  model.orderRelations();
  EXPECT_EQ(model.index().parent("x"), "a");
  EXPECT_EQ(model.index().children("a"), std::vector<std::string>{"x"});
  EXPECT_TRUE(model.index().children("z").empty());
  EXPECT_TRUE(model.index().descends("x", "a"));
}

TEST_F(TestIndex, RelationsPutInOrderKeepTheTreeWhenTheContainsKeepTheirOrder) {
  // DS-1236: only the uses and the inherits move; the contains keep their order, and the tree answers as before
  model.declare(entity(Kind::Module, "p@n", "p@"));
  model.relate({"contains", "p", "p@n", {}, ""});      // after p > p@m, and ordered after it too
  model.relate({"uses", "p@m::A", "p@m::B", {}, ""});  // from p@m::A: ordered before the relations from p@m::B
  const std::string before = model.index().parent("p@m");
  const std::vector<std::string> held = model.index().children("p@m");
  const std::vector<std::string> up = model.index().holders("p@m::A::run");
  model.orderRelations();
  EXPECT_EQ(model.index().parent("p@m"), before);
  EXPECT_EQ(model.index().children("p@m"), held);
  EXPECT_EQ(model.index().children("p"), (std::vector<std::string>{"p@m", "p@n"}));
  EXPECT_EQ(model.index().holders("p@m::A::run"), up);
  EXPECT_TRUE(model.index().descends("p@m::A::run", "p"));
}

TEST_F(TestIndex, TheTreeFollowsWhatIsDeclaredAfterItWasAsked) {
  EXPECT_TRUE(model.index().children("p@m::B").empty());
  model.declare(entity(Kind::Method, "p@m::B::stop", "p@m::B"));
  EXPECT_EQ(model.index().children("p@m::B"), std::vector<std::string>{"p@m::B::stop"});
}

TEST_F(TestIndex, WhatDescendsFromABoxIsAnsweredByItsInterval) {
  // DS-506: whether one holds the other, directly or through others; nothing descends from itself
  EXPECT_TRUE(model.index().descends("p@m", "p"));
  EXPECT_TRUE(model.index().descends("p@m::A::run", "p"));
  EXPECT_TRUE(model.index().descends("p@m::A::run", "p@m::A"));
  EXPECT_FALSE(model.index().descends("p@m::A::run", "p@m::B"));  // a sibling's
  EXPECT_FALSE(model.index().descends("p", "p@m"));               // upward
  EXPECT_FALSE(model.index().descends("p@m::A", "p@m::A"));       // itself
  EXPECT_FALSE(model.index().descends("p@m::Nobody", "p"));       // an id the tree does not hold
  EXPECT_FALSE(model.index().descends("p@m::A", "nobody"));
}

TEST_F(TestIndex, AChangeToTheTreeIsAnsweredByNewIntervals) {
  EXPECT_FALSE(model.index().descends("p@m::B::stop", "p@m"));
  model.declare(entity(Kind::Method, "p@m::B::stop", "p@m::B"));  // declared after the intervals were numbered
  EXPECT_TRUE(model.index().descends("p@m::B::stop", "p@m"));
  EXPECT_TRUE(model.index().descends("p@m::B::stop", "p"));
  model.declare(entity(Kind::Package, "q"));
  model.relate({"contains", "q", "p", {}, ""});  // the whole tree moves under a new top
  EXPECT_TRUE(model.index().descends("p@m::B::stop", "q"));
  EXPECT_FALSE(model.index().descends("q", "p"));
}

TEST_F(TestIndex, TheHoldersOfAnIdComeUpToTheTopAndFollowAChange) {
  EXPECT_EQ(model.index().holders("p@m::A::run"), (std::vector<std::string>{"p@m::A", "p@m", "p"}));
  EXPECT_EQ(model.index().holders("p@m::A::run"), (std::vector<std::string>{"p@m::A", "p@m", "p"}));  // memoised
  EXPECT_TRUE(model.index().holders("p").empty());
  EXPECT_TRUE(model.index().holders("p@m::Nobody").empty());
  model.declare(entity(Kind::Package, "q"));
  model.relate({"contains", "q", "p", {}, ""});
  EXPECT_EQ(model.index().holders("p@m::A::run"), (std::vector<std::string>{"p@m::A", "p@m", "p", "q"}));
}

TEST_F(TestIndex, TheChildrenOfOneKindComeInTheOrderOfTheTree) {
  model.declare(entity(Kind::Enum, "p@m::E", "p@m"));
  EXPECT_EQ(model.index().childrenOfKind("p@m", "class"), (std::vector<std::string>{"p@m::A", "p@m::B"}));
  EXPECT_EQ(model.index().childrenOfKind("p@m", "enum"), std::vector<std::string>{"p@m::E"});
  EXPECT_EQ(model.index().childrenOfKind("p", "module"), std::vector<std::string>{"p@m"});
  EXPECT_TRUE(model.index().childrenOfKind("p@m", "interface").empty());
  EXPECT_TRUE(model.index().childrenOfKind("p@m::Nobody", "class").empty());
}

TEST_F(TestIndex, AnArtefactIsFoundByAnyRevisionOrNone) {
  model.declare(entity(Kind::Requirement, "REQ-00001-2"));
  EXPECT_EQ(model.index().revisionOf("REQ-00001-1"), "REQ-00001-2");
  EXPECT_EQ(model.index().revisionOf("REQ-00001"), "REQ-00001-2");
  EXPECT_EQ(model.index().revisionOf("REQ-00009-1"), "");
  model.declare(entity(Kind::Requirement, "REQ-00002-1", "", true));  // only referenced
  EXPECT_EQ(model.index().revisionOf("REQ-00002-1"), "");
}

TEST_F(TestIndex, ARenameMovesEverythingIndexedByTheOldIdentity) {
  ASSERT_TRUE(model.rename("p@m::A", "p@m::Z"));
  EXPECT_TRUE(model.index().from("p@m::A::run").empty());
  EXPECT_EQ(model.index().from("p@m::Z::run").size(), 1u);
  EXPECT_EQ(model.index().to("p@m::Z").size(), 2u);
  EXPECT_EQ(model.index().members("p@m::Z"), std::vector<std::string>{"p@m::Z::run"});
  EXPECT_EQ(model.index().parent("p@m::Z::run"), "p@m::Z");
}

TEST_F(TestIndex, ACopyOfTheModelAnswersForItself) {
  Model copy = model;
  copy.relate({"uses", "p@m::A", "p@m::B", {}, ""});
  EXPECT_EQ(copy.index().from("p@m::A").size(), 1u);
  EXPECT_TRUE(model.index().from("p@m::A").empty());
}

}  // namespace
