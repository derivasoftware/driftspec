#include <gtest/gtest.h>

#include "drift/ds/render/Look.hpp"

namespace {

/// How driftspec draws (DS-647): the look's theme is driftspec's palette as driftcore's theme, and its notation
/// driftspec's words.
TEST(TestLook, ItsThemeIsDriftSpecsPaletteAndItsNotationDriftSpecsWords) {
  const drift::ds::render::Look look;
  const drift::ds::theme::DrawingPalette palette;
  EXPECT_EQ(look.theme().tokens().size(), palette.palette().tokens().size());
  EXPECT_EQ(look.theme().drawingStyleSheet(), palette.palette().drawingStyleSheet());
  EXPECT_EQ(look.notation().badgeOf("requirement", false), "R");
  EXPECT_TRUE(look.notation().routesCurved("state"));
}

}  // namespace
