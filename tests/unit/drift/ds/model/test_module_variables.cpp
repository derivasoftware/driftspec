#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/ModuleVariables.hpp"

namespace {

using drift::ds::model::Entity;
using drift::ds::model::Kind;

Entity member(Kind kind, const std::string& name, const std::string& file, int line) {
  Entity e;
  e.kind = kind;
  e.name = name;
  e.location.file = file;
  e.location.line = line;
  return e;
}

std::vector<std::string> names(const std::vector<const Entity*>& got) {
  std::vector<std::string> out;
  for (const Entity* e : got) out.push_back(e->name);
  return out;
}

/// A module's variables (DS-26, DS-983): its attributes among its members, as written, by file and then line.
TEST(TestModuleVariables, TheAttributesAmongTheMembersInTheOrderTheyAreWritten) {
  const Entity late = member(Kind::Attribute, "late", "a.ds", 9), run = member(Kind::Function, "run", "a.ds", 5),
               early = member(Kind::Attribute, "early", "a.ds", 3), other = member(Kind::Attribute, "other", "b.ds", 1),
               box = member(Kind::Class, "Box", "a.ds", 1);
  EXPECT_EQ(names(drift::ds::model::ModuleVariables::of({&other, &late, &run, &early, &box, nullptr})),
            (std::vector<std::string>{"early", "late", "other"}));
}

TEST(TestModuleVariables, TwoOfOneLineKeepTheOrderGivenAndAModuleWithNoneHasNone) {
  const Entity b = member(Kind::Attribute, "b", "a.ds", 4), a = member(Kind::Attribute, "a", "a.ds", 4),
               f = member(Kind::Function, "f", "a.ds", 2);
  EXPECT_EQ(names(drift::ds::model::ModuleVariables::of({&b, &a})), (std::vector<std::string>{"b", "a"}));
  EXPECT_TRUE(drift::ds::model::ModuleVariables::of({&f}).empty());
  EXPECT_TRUE(drift::ds::model::ModuleVariables::of({}).empty());
}

}  // namespace
