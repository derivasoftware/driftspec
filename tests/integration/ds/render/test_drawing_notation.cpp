#include <gtest/gtest.h>

#include <string>

#include "ds/render/DrawingNotation.hpp"
#include "ds/render/Ir.hpp"

namespace {

/// DriftSpec's notation handed to driftcore (DS-613) says what ds's render says in code today: each classifier's
/// badge, the sections that hold members, which edges go up a hierarchy; so the two are kept in step until the render
/// is driftcore's (M5).
TEST(TestDrawingNotation, ItBadgesEveryClassifierAsDsRenderDoes) {
  const ds::render::DrawingNotation drawing;
  const auto& n = drawing.notation();
  for (const char* c :
       {"class", "interface", "enum", "dataclass", "function", "struct", "requirement", "constraint", "verification", "", "widget"})
    for (bool abstract : {false, true}) EXPECT_EQ(n.badgeOf(c, abstract), ds::render::IrNode::badgeOf(c, abstract)) << c << " " << abstract;
}

TEST(TestDrawingNotation, ItsMembersSectionsAndHierarchiesAreDsRenders) {
  const ds::render::DrawingNotation drawing;
  const auto& n = drawing.notation();
  for (const char* s : {"attributes", "methods", "literals", "notes"})
    EXPECT_EQ(n.holdsMembers(s), ds::render::IrNode::holdsMembers(s)) << s;
  for (const char* k : {"inheritance", "realization", "composition", "aggregation", "dependency", "association", "attachment"})
    EXPECT_EQ(n.edgeOf(k).hierarchy, std::string(k) == "inheritance" || std::string(k) == "realization") << k;  // Layout::isHierarchy
  EXPECT_TRUE(n.isActor("actor"));
  EXPECT_TRUE(n.routesCurved("state"));
  EXPECT_FALSE(n.routesCurved("class"));
}

}  // namespace
