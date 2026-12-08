#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/model/DeclaredNames.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::ds::model::DeclaredNames;
using drift::ds::model::Entity;
using drift::ds::model::Kind;
using Names = std::vector<std::string>;

/// What each scope declares, an artefact's revisions and a package's classes, by name (DS-764, REQ-00730-1).
class TestDeclaredNames : public ::testing::Test {
 protected:
  static Entity entity(Kind kind, const std::string& scope, const std::string& name, const std::string& id, bool expected = false) {
    Entity e;
    e.kind = kind;
    e.scope = scope;
    e.name = name;
    e.id = id;
    e.expected = expected;
    return e;
  }
  static Entity cls(const std::string& name, bool expected = false) { return entity(Kind::Class, "p@m", name, "p@m::" + name, expected); }
  DeclaredNames names;
};

TEST_F(TestDeclaredNames, MembersComeInTheOrderOfTheNames) {
  for (const char* n : {"C", "A", "B"}) names.enter(cls(n));
  EXPECT_EQ(names.members("p@m"), (Names{"p@m::A", "p@m::B", "p@m::C"}));
  EXPECT_EQ(names.members("p@"), Names{});
}

TEST_F(TestDeclaredNames, AnExpectedEntityIsAMemberAndNothingElse) {
  names.enter(cls("A", true));
  EXPECT_EQ(names.members("p@m"), Names{"p@m::A"});
  EXPECT_EQ(names.named("p@", "A"), Names{});
  EXPECT_EQ(names.revisionOf("p@m::A"), "");
}

TEST_F(TestDeclaredNames, WhatLeavesIsAnsweredNoMore) {
  names.enter(cls("A"));
  names.enter(cls("B"));
  names.leave(cls("A"));
  EXPECT_EQ(names.members("p@m"), Names{"p@m::B"});
  EXPECT_EQ(names.named("p@", "A"), Names{});
  EXPECT_EQ(names.revisionOf("p@m::A"), "");
  names.leave(cls("Z"));                                      // never entered
  names.leave(entity(Kind::Class, "q@", "Q", "q@Q", false));  // nor anything of its scope
  EXPECT_EQ(names.members("p@m"), Names{"p@m::B"});
}

TEST_F(TestDeclaredNames, AnExpectedEntityLeavesItsScope) {
  names.enter(cls("A", true));
  names.leave(cls("A", true));
  EXPECT_EQ(names.members("p@m"), Names{});
}

TEST_F(TestDeclaredNames, WhatWasExpectedIsReplacedByItsDeclarationInTheSameScopeOrAnother) {
  names.enter(cls("A", true));
  names.replace(cls("A", true), cls("A"));
  EXPECT_EQ(names.members("p@m"), Names{"p@m::A"});  // once
  EXPECT_EQ(names.named("p@", "A"), Names{"p@m::A"});
  EXPECT_EQ(names.revisionOf("p@m::A"), "p@m::A");
  const Entity moved = entity(Kind::Class, "q@", "A", "p@m::A");
  names.replace(cls("A"), moved);
  EXPECT_EQ(names.members("p@m"), Names{});
  EXPECT_EQ(names.members("q@"), Names{"p@m::A"});
  EXPECT_EQ(names.named("p@", "A"), Names{});
  EXPECT_EQ(names.named("q@", "A"), Names{"p@m::A"});
}

TEST_F(TestDeclaredNames, TheGreatestRevisionAnswersForTheArtefact) {
  for (const char* id : {"REQ-00001-2", "REQ-00001-10", "REQ-00001-1"}) names.enter(entity(Kind::Requirement, "", id, id));
  for (const char* asked : {"REQ-00001", "REQ-00001-1", "REQ-00001-7"})
    EXPECT_EQ(names.revisionOf(asked), "REQ-00001-10");  // the highest by its number, not the last as text orders them (DS-972)
  names.leave(entity(Kind::Requirement, "", "REQ-00001-10", "REQ-00001-10"));
  EXPECT_EQ(names.revisionOf("REQ-00001"), "REQ-00001-2");
  EXPECT_EQ(names.revisionOf("REQ-00002"), "");
}

TEST_F(TestDeclaredNames, ClassesAndEnumsAreNamedByTheirPackage) {
  names.enter(entity(Kind::Enum, "p@z", "A", "p@z::A"));
  names.enter(cls("A"));
  names.enter(entity(Kind::Module, "p@", "A", "p@A"));  // neither a class nor an enum
  names.enter(entity(Kind::Class, "", "A", "A"));       // in no package
  EXPECT_EQ(names.named("p@", "A"), (Names{"p@m::A", "p@z::A"}));
  EXPECT_EQ(names.named("", "A"), Names{"A"});
  EXPECT_EQ(names.named("p@", "B"), Names{});
  names.leave(entity(Kind::Enum, "p@z", "A", "p@z::A"));
  EXPECT_EQ(names.named("p@", "A"), Names{"p@m::A"});
}

TEST_F(TestDeclaredNames, ANameSharedByManyIsKeptOnce) {
  names.enter(cls("A"));
  const std::size_t once = names.kept();  // p@m::A, p@m, p@ and A
  EXPECT_EQ(once, 4u);
  names.enter(cls("B"));  // adds its identity and its name; its scope and its package are kept
  EXPECT_EQ(names.kept(), once + 2);
}

TEST_F(TestDeclaredNames, WhatEntersAfterAQuestionComesInItsPlace) {
  for (const char* n : {"D", "B"}) names.enter(cls(n));
  EXPECT_EQ(names.members("p@m"), (Names{"p@m::B", "p@m::D"}));
  for (const char* n : {"C", "A"}) names.enter(cls(n));
  EXPECT_EQ(names.members("p@m"), (Names{"p@m::A", "p@m::B", "p@m::C", "p@m::D"}));
  names.leave(cls("B"));
  EXPECT_EQ(names.members("p@m"), (Names{"p@m::A", "p@m::C", "p@m::D"}));
}

TEST_F(TestDeclaredNames, ACopyAnswersForItself) {
  names.enter(cls("A"));
  DeclaredNames copy = names;
  copy.enter(cls("B"));
  names.leave(cls("A"));
  EXPECT_EQ(copy.members("p@m"), (Names{"p@m::A", "p@m::B"}));
  EXPECT_EQ(names.members("p@m"), Names{});
}

}  // namespace
