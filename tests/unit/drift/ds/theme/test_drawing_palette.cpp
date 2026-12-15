#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "drift/ds/theme/DrawingPalette.hpp"

namespace {

/// DriftSpec's palette for driftcore (DS-613): its drawing tokens, its own two pages with their tokens and stylesheets
/// (the viewer's are driftcore's, DS-1186),
/// the stylesheet its drawings carry with a rule per kind, and a terminal badge for each kind, an abstract class's apart.
TEST(TestDrawingPalette, ItHandsItsTokensPagesAndBadges) {
  const drift::ds::theme::DrawingPalette drawing;
  const auto& p = drawing.palette();
  EXPECT_FALSE(p.tokens().empty());
  for (const char* page : {"playground", "design-page"}) {
    ASSERT_TRUE(p.pages().count(page)) << page;
    EXPECT_FALSE(p.pages().at(page).empty()) << page;
    ASSERT_TRUE(p.pageStyleSheets().count(page)) << page;
    EXPECT_NE(p.pageStyleSheets().at(page).find("{{"), std::string::npos) << page;
  }
  EXPECT_EQ(p.pages().size(), 2u);
  EXPECT_NE(p.drawingStyleSheet().find(".pr-classifier-requirement"), std::string::npos);
  EXPECT_EQ(p.badges().size(), 9u);
  EXPECT_EQ(p.abstractBadge(), "35");
  EXPECT_TRUE(p.abstractKinds().count("class"));
}

const drift::core::theme::Token& named(const std::vector<drift::core::theme::Token>& tokens, const std::string& name) {
  for (const auto& t : tokens)
    if (t.name == name) return t;
  ADD_FAILURE() << "no token " << name;
  static const drift::core::theme::Token none{};
  return none;
}

/// over `share` of the way from under, worked out here apart from the palette: CSS's color-mix(in srgb)
std::string mix(const std::string& over, const std::string& under, double share) {
  char out[8];
  int c[3];
  for (int i = 0; i < 3; ++i) {
    const double a = std::strtol(over.substr(1 + 2 * i, 2).c_str(), nullptr, 16);
    const double b = std::strtol(under.substr(1 + 2 * i, 2).c_str(), nullptr, 16);
    c[i] = int(a * share + b * (1 - share) + .5);
  }
  std::snprintf(out, sizeof out, "#%02x%02x%02x", c[0], c[1], c[2]);
  return out;
}

/// A drawing's tokens are the playground's colours its rules give them (DS-490): its text is the playground's fg, its
/// requirement lines the playground's c-req, light and dark.
TEST(TestDrawingPalette, ADrawingTakesThePlaygroundsColours) {
  const drift::ds::theme::DrawingPalette drawing;
  const auto& playground = drawing.palette().pages().at("playground");
  for (const auto& [mine, its] : std::vector<std::pair<std::string, std::string>>{{"text", "fg"}, {"line-requirement", "c-req"}}) {
    EXPECT_EQ(named(drawing.palette().tokens(), mine).light, named(playground, its).light) << mine;
    EXPECT_EQ(named(drawing.palette().tokens(), mine).dark, named(playground, its).dark) << mine;
  }
}

/// What the viewer's tokens must be is the playground's for the same role (DS-495), a soft tint mixed from it as the
/// playground mixes them: accent is the brand, accent-soft the brand 18% over the panel.
TEST(TestDrawingPalette, TheViewerTakesThePlaygroundsColoursAndMixesItsTints) {
  const drift::ds::theme::DrawingPalette drawing;
  const auto& playground = drawing.palette().pages().at("playground");
  const auto viewer = drift::ds::theme::DrawingPalette::viewerAsThePlayground();
  EXPECT_EQ(named(viewer, "accent").light, named(playground, "brand").light);
  EXPECT_EQ(named(viewer, "accent-soft").light, mix(named(playground, "brand").light, named(playground, "panel").light, .18));
  EXPECT_EQ(named(viewer, "accent-soft").dark, mix(named(playground, "brand").dark, named(playground, "panel").dark, .18));
}

}  // namespace
