#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

#include "drift/core/theme/Theme.hpp"
#include "drift/core/theme/Writers.hpp"
#include "drift/ds/theme/DrawingPalette.hpp"

namespace {

std::string read(const std::string& path) {
  // a path of ds's tree, or one already whole: the viewer's files are driftcore's (DS-1072)
  const std::filesystem::path file =
      std::filesystem::path(path).is_absolute() ? std::filesystem::path(path) : std::filesystem::path(DRIFTSPEC_SOURCE_DIR) / path;
  std::ifstream in(file, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

/// What a page holds between its theme markers (tools/theme.py): the colours it was written with.
std::string region(const std::string& text, const std::string& page) {
  const std::string open = "/* theme: " + page + ", ";
  const std::size_t at = text.find(open);
  if (at == std::string::npos) return "no markers";
  const std::size_t begin = text.find("*/\n", at) + 3;
  return text.substr(begin, text.find("/* end theme: " + page + " */", begin) - begin);
}

/// DriftSpec's look has one source, its drawing palette (CST-00012-1, DS-647): driftcore's theme, handed it, writes
/// each of DriftSpec's pages the colours that page carries, so a value moved or lost in the palette shows here.
TEST(TestDrawingPalette, DriftcoresThemeWritesEachPageTheColoursItCarries) {
  const drift::ds::theme::DrawingPalette palette;
  const drift::core::theme::Theme theme{palette.palette()};
  const std::map<std::string, std::string> pages{{"viewer", std::string(DRIFTCORE_VIEWER_DIR) + "/scene.html"},
                                                 {"viewer-night", std::string(DRIFTCORE_VIEWER_DIR) + "/themes/night.css"},
                                                 {"live", std::string(DRIFTCORE_PYTHON_DIR) + "/drift_core/live/live_page.py"},
                                                 {"playground", "playground/web/index.html"},
                                                 {"design-page", "tools/design_page.py"}};
  for (const auto& [page, file] : pages)
    EXPECT_EQ(drift::core::theme::PageVariables(page).write(theme), region(read(file), page)) << page << " in " << file;
}

/// And its drawings: the stylesheet a drawing carries and what a sequence adds to it are the pinned ones (DS-393,
/// DS-490), and each kind's terminal badge is DriftSpec's (DS-441).
TEST(TestDrawingPalette, ItsDrawingsCarryThePinnedStyleSheetsAndBadges) {
  const drift::ds::theme::DrawingPalette palette;
  const drift::core::theme::Theme theme{palette.palette()};
  EXPECT_EQ(drift::core::theme::SvgStyleSheet().write(theme), read("tests/unit/drift/ds/theme/fixtures/style.css"));
  EXPECT_EQ(drift::core::theme::SequenceStyleSheet().write(theme), read("tests/unit/drift/ds/theme/fixtures/sequence.css"));
  const std::map<std::string, std::string> badges{{"class", "34"},     {"", "34"},        {"interface", "35"},   {"enum", "32"},
                                                  {"dataclass", "33"}, {"function", "2"}, {"requirement", "35"}, {"verification", "32"},
                                                  {"constraint", "33"}};
  EXPECT_EQ(theme.badges(), badges);
  EXPECT_EQ(theme.abstractBadge(), "35");
}

/// A drawing opened on its own, or used as an image, is the document itself: no element is above it. Each dark rule of its
/// stylesheet names it as the root too, so it follows a dark reader as a drawing inside a page does (DS-861, DIA-11).
TEST(TestDrawingPalette, ADrawingThatIsTheWholeDocumentTakesTheDarkPalette) {
  const drift::ds::theme::DrawingPalette palette;
  const std::string sheet = drift::core::theme::SvgStyleSheet().write(drift::core::theme::Theme{palette.palette()});
  const std::string dark = "@media (prefers-color-scheme: dark) {";
  int rules = 0;
  for (std::size_t at = sheet.find(dark); at != std::string::npos; at = sheet.find(dark, at + 1), ++rules) {
    const std::string selector = sheet.substr(at + dark.size(), sheet.find('{', at + dark.size()) - at - dark.size());
    EXPECT_NE(selector.find(".pr-diagram:root:not([data-theme=\"light\"])"), std::string::npos) << selector;
  }
  EXPECT_EQ(rules, 1);  // the palette's; the old diff mark's rule is gone (DS-878)
}

}  // namespace
