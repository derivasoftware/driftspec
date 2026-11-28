#include <gtest/gtest.h>

#include <string>

#include "drift/core/theme/Theme.hpp"
#include "drift/core/theme/Writers.hpp"
#include "ds/theme/DrawingPalette.hpp"
#include "ds/theme/Theme.hpp"
#include "ds/theme/Writers.hpp"

namespace {

/// DriftSpec's palette handed to driftcore's theme (DS-613) is DriftSpec's look: every form driftcore's writers write
/// from it is what ds::theme writes today, byte for byte, so the palette and ds's own theme are kept in step until the
/// theme is driftcore's (M5).
TEST(TestDrawingPalette, DriftcoresThemeWritesEveryFormAsDsThemeDoes) {
  const ds::theme::DrawingPalette palette;
  const drift::core::theme::Theme core{palette.palette()};
  const ds::theme::Theme own;
  const auto coreWriters = drift::core::theme::ThemeWriterFactory::of(core);
  const auto ownWriters = ds::theme::ThemeWriterFactory::of();
  ASSERT_EQ(coreWriters.size(), ownWriters.size());
  for (const auto& w : ownWriters) {
    ASSERT_TRUE(coreWriters.count(w.first)) << w.first;
    EXPECT_EQ(coreWriters.at(w.first)->write(core), w.second->write(own)) << w.first;
  }
}

/// The values themselves, not only where they go: each drawing token, light and dark, is ds's, and a host that paints
/// a terminal's cells gives each code the colour ds gives it.
TEST(TestDrawingPalette, ItsTokensAndCellColoursAreDsThemes) {
  const ds::theme::DrawingPalette palette;
  const drift::core::theme::Theme core{palette.palette()};
  const ds::theme::Theme own;
  ASSERT_EQ(core.tokens().size(), own.tokens().size());
  for (std::size_t i = 0; i < own.tokens().size(); ++i) {
    EXPECT_EQ(core.tokens()[i].name, own.tokens()[i].name);
    EXPECT_EQ(core.tokens()[i].light, own.tokens()[i].light) << own.tokens()[i].name;
    EXPECT_EQ(core.tokens()[i].dark, own.tokens()[i].dark) << own.tokens()[i].name;
  }
  EXPECT_EQ(core.cellColours(), own.cellColours());
}

}  // namespace
