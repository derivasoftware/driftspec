#include <gtest/gtest.h>

#include <string>

#include "drift/ds/theme/DrawingPalette.hpp"

namespace {

/// DriftSpec's palette for driftcore (DS-613): its drawing tokens, its five pages with their tokens and stylesheets,
/// the stylesheet its drawings carry with a rule per kind, and a terminal badge for each kind, an abstract class's apart.
TEST(TestDrawingPalette, ItHandsItsTokensPagesAndBadges) {
  const drift::ds::theme::DrawingPalette drawing;
  const auto& p = drawing.palette();
  EXPECT_FALSE(p.tokens().empty());
  for (const char* page : {"viewer", "viewer-night", "live", "playground", "design-page"}) {
    ASSERT_TRUE(p.pages().count(page)) << page;
    EXPECT_FALSE(p.pages().at(page).empty()) << page;
    ASSERT_TRUE(p.pageStyleSheets().count(page)) << page;
    EXPECT_NE(p.pageStyleSheets().at(page).find("{{"), std::string::npos) << page;
  }
  EXPECT_EQ(p.pages().size(), 5u);
  EXPECT_NE(p.drawingStyleSheet().find(".pr-classifier-requirement"), std::string::npos);
  EXPECT_EQ(p.badges().size(), 9u);
  EXPECT_EQ(p.abstractBadge(), "35");
  EXPECT_TRUE(p.abstractKinds().count("class"));
}

}  // namespace
