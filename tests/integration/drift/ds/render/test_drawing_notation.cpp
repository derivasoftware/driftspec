// @verifies VER-00388-2
#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

#include "drift/ds/render/DrawingNotation.hpp"

namespace {

/// DriftSpec's notation, what driftcore's renderer draws its words with (DS-613, DS-647): each classifier's badge, the
/// same letter in the SVG and in the text drawing (DS-118), an abstract class's A, a classifier the table does not
/// name its first letter; the sections that hold members; which edges go up a hierarchy; the actor and the state
/// diagram's curves.
TEST(TestDrawingNotation, ItBadgesEveryClassifierWithItsLetter) {
  const drift::ds::render::DrawingNotation drawing;
  const auto& n = drawing.notation();
  for (const auto& [c, letter] : std::vector<std::pair<std::string, std::string>>{{"class", "C"},
                                                                                  {"interface", "I"},
                                                                                  {"enum", "E"},
                                                                                  {"dataclass", "D"},
                                                                                  {"function", "f"},
                                                                                  {"struct", "S"},
                                                                                  {"requirement", "R"},
                                                                                  {"constraint", "K"},
                                                                                  {"verification", "V"},
                                                                                  {"usecase", "U"},
                                                                                  {"widget", "W"},
                                                                                  {"namespace", "M"}}) {  // a module (DS-676)
    EXPECT_EQ(n.badgeOf(c, false), letter) << c;
    EXPECT_EQ(n.badgeOf(c, true), letter) << c;  // a named classifier keeps its letter when abstract
  }
  EXPECT_EQ(n.badgeOf("", false), "C");  // a class names no classifier
  EXPECT_EQ(n.badgeOf("", true), "A");   // an abstract one is A
}

TEST(TestDrawingNotation, ItsMembersSectionsHierarchiesActorAndCurves) {
  const drift::ds::render::DrawingNotation drawing;
  const auto& n = drawing.notation();
  EXPECT_TRUE(n.holdsMembers("attributes"));
  EXPECT_TRUE(n.holdsMembers("methods"));
  for (const char* offered : {"literals", "notes", "package", "namespace", "interface", "class", "dataclass", "enum", "function"})
    EXPECT_FALSE(n.holdsMembers(offered)) << offered;  // a compartment of a closed box: names, all of that kind
  for (const char* k : {"inheritance", "realization", "composition", "aggregation", "dependency", "association", "attachment"})
    EXPECT_EQ(n.edgeOf(k).hierarchy, std::string(k) == "inheritance" || std::string(k) == "realization") << k;
  EXPECT_TRUE(n.isActor("actor"));
  EXPECT_TRUE(n.routesCurved("state"));
  EXPECT_FALSE(n.routesCurved("class"));
}

}  // namespace
