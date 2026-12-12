#include <gtest/gtest.h>

#include <string>

#include "drift/core/delta/Side.hpp"
#include "drift/ds/export/MatchHints.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::ds::exporter::MatchHints;

drift::ds::model::Entity entity(drift::ds::model::Kind kind, const std::string& scope, const std::string& name) {
  drift::ds::model::Entity e;
  e.kind = kind;
  e.scope = scope;
  e.name = name;
  e.id = scope + "::" + name;
  return e;
}

/// Two versions of one design: a class, a requirement at its first revision, then the class and the requirement at its
/// second (REQ-01477-1).
class TestMatchHints : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model before{metamodel};
  drift::ds::model::Model after{metamodel};
  MatchHints hints;

  void SetUp() override {
    before.declare(entity(drift::ds::model::Kind::Class, "p@m", "Cart"));
    before.declare(entity(drift::ds::model::Kind::Requirement, "p@m", "REQ-00004-1"));
    before.declare(entity(drift::ds::model::Kind::Requirement, "p@m", "REQ-00005"));
    after.declare(entity(drift::ds::model::Kind::Requirement, "p@m", "REQ-00004-2"));
    hints.add(before);
    hints.add(after);
  }
};

/// A key's name is the one its entity was declared with, in either version; a key neither holds is its own name
/// (REQ-01477-1).
TEST_F(TestMatchHints, NamesAKeyAsItsEntityWasDeclared) {
  EXPECT_EQ(hints.name("p@m::Cart", "class"), "Cart");
  EXPECT_EQ(hints.name("p@m::REQ-00004-2", "requirement"), "REQ-00004-2");
  EXPECT_EQ(hints.name("p@m::Nowhere", "class"), "p@m::Nowhere");
}

/// An artefact written with a revision has its name without it as its lineage, in its place; every revision of it
/// shares it, and anything else has none (REQ-01477-1).
TEST_F(TestMatchHints, GivesAnArtefactWithARevisionItsNameWithoutIt) {
  EXPECT_EQ(hints.lineage("p@m::REQ-00004-1", "requirement"), "p@m::REQ-00004");
  EXPECT_EQ(hints.lineage("p@m::REQ-00004-2", "requirement"), "p@m::REQ-00004");
  EXPECT_EQ(hints.lineage("p@m::REQ-00005", "requirement"), "");
  EXPECT_EQ(hints.lineage("p@m::Cart", "class"), "");
  EXPECT_EQ(hints.lineage("p@m::Nowhere", "class"), "");
}

/// A kind is related to itself, a function to a method and a package to a module, either way, and to nothing else
/// (REQ-01477-1).
TEST_F(TestMatchHints, RelatesTheKindsDsLetsAnElementMoveBetween) {
  EXPECT_TRUE(hints.related("class", "class"));
  EXPECT_TRUE(hints.related("function", "method"));
  EXPECT_TRUE(hints.related("method", "function"));
  EXPECT_TRUE(hints.related("package", "module"));
  EXPECT_TRUE(hints.related("module", "package"));
  EXPECT_FALSE(hints.related("class", "interface"));
  EXPECT_FALSE(hints.related("function", "class"));
}

/// Each version names its own keys; a third version added drops the first, the one after becoming the one before
/// (DS-1089).
TEST_F(TestMatchHints, HoldsTwoVersionsAndAThirdDropsTheFirst) {
  using drift::core::delta::Side;
  EXPECT_EQ(hints.name(Side::Before, "p@m::Cart", "class"), "Cart");
  EXPECT_EQ(hints.name(Side::After, "p@m::Cart", "class"), "p@m::Cart");
  drift::ds::model::Model third{metamodel};
  third.declare(entity(drift::ds::model::Kind::Class, "p@m", "Till"));
  hints.add(third);
  EXPECT_EQ(hints.name("p@m::Cart", "class"), "p@m::Cart");
  EXPECT_EQ(hints.name(Side::Before, "p@m::REQ-00004-2", "requirement"), "REQ-00004-2");
  EXPECT_EQ(hints.name(Side::After, "p@m::Till", "class"), "Till");
}

/// A class derives from what it inherits, through any number of inherits in the version after, and a cycle ends.
TEST_F(TestMatchHints, AClassDerivesFromWhatItInheritsFollowedUp) {
  drift::ds::model::Model derived{metamodel};
  for (const char* name : {"A", "B", "C", "D"}) derived.declare(entity(drift::ds::model::Kind::Class, "p@m", name));
  derived.relate({"inherits", "p@m::A", "p@m::B", {}, ""});
  derived.relate({"inherits", "p@m::B", "p@m::C", {}, ""});
  derived.relate({"inherits", "p@m::C", "p@m::A", {}, ""});  // a cycle a design may write
  hints.add(derived);
  EXPECT_TRUE(hints.inheritsFrom("p@m::A", "p@m::B"));
  EXPECT_TRUE(hints.inheritsFrom("p@m::A", "p@m::C"));
  EXPECT_FALSE(hints.inheritsFrom("p@m::A", "p@m::D"));
  EXPECT_FALSE(hints.inheritsFrom("p@m::D", "p@m::A"));
}

}  // namespace
