#include <gtest/gtest.h>

#include <string>

#include "drift/core/render/Ir.hpp"
#include "drift/core/render/Layout.hpp"
#include "drift/core/render/Svg.hpp"
#include "drift/core/render/Text.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/core/theme/Writers.hpp"
#include "drift/ds/render/Look.hpp"

namespace {

/// The renderers read their style from the theme handed to them (DS-393): the stylesheets an SVG carries are what the
/// theme's writers write, the terminal colours each role with the theme's code, and a box grows by the theme's advance.
class TestThemeDrawings : public ::testing::Test {
 protected:
  const drift::ds::render::Look look;
  const drift::core::theme::Theme& theme = look.theme();

  static drift::core::render::IrDocument document(const std::string& json) { return drift::core::render::IrDocument::parse(json); }
};

TEST_F(TestThemeDrawings, ADrawingCarriesTheStyleSheetItsThemeWrites) {
  const std::string svg =
      drift::core::render::Svg(theme, look.notation())
          .render(document(
              R"J({"ir": 1, "title": "t", "nodes": [{"id": "A", "kind": "box", "label": "A"}, {"id": "B", "kind": "box", "label": "B"}],
          "edges": [{"from": "A", "to": "B", "kind": "dependency"}]})J"));
  EXPECT_NE(svg.find("<style>" + drift::core::theme::SvgStyleSheet().write(theme) + "</style>"), std::string::npos);
}

TEST_F(TestThemeDrawings, ASequenceCarriesWhatItsThemeAddsForSequences) {
  const std::string svg =
      drift::core::render::Svg(theme, look.notation())
          .render(document(
              R"J({"ir": 1, "title": "s", "nodes": [{"id": "a", "kind": "lifeline", "label": "a"}, {"id": "b", "kind": "lifeline", "label": "b"}],
          "edges": [{"from": "a", "to": "b", "kind": "message", "label": "run()", "order": 0}]})J"));
  EXPECT_NE(svg.find(drift::core::theme::SvgStyleSheet().write(theme) + drift::core::theme::SequenceStyleSheet().write(theme)),
            std::string::npos);
}

TEST_F(TestThemeDrawings, TheTerminalDrawingColoursEachRoleAsItsThemeSays) {
  const std::string drawn =
      drift::core::render::Text(theme, look.notation())
          .render(
              document(
                  R"J({"ir": 1, "title": "t", "nodes": [{"id": "A", "kind": "box", "label": "A"}, {"id": "B", "kind": "box", "label": "B"}],
                   "edges": [{"from": "A", "to": "B", "kind": "dependency", "label": "uses", "refs": {"change": "changed"}}]})J"),
              true);
  EXPECT_NE(drawn.find("\x1b[" + theme.sgr(drift::core::theme::Role::changed) + "m"), std::string::npos);
}

TEST_F(TestThemeDrawings, ABoxGrowsByTheThemesAdvanceForEachCharacter) {
  for (const auto sink : {drift::core::theme::Sink::svg, drift::core::theme::Sink::text}) {
    const drift::core::theme::Measures m = theme.measures(sink);
    const drift::core::render::Layout layout(
        sink == drift::core::theme::Sink::svg ? drift::core::render::Metrics::svg(m) : drift::core::render::Metrics::text(m),
        look.notation());
    const auto box = [](const std::string& label) {
      drift::core::render::IrNode n;
      n.id = label;
      n.kind = "box";
      n.label = label;
      return n;
    };
    EXPECT_EQ(layout.sizeOf(box("abcdefghijklmnopqrstuvwxyz")).w - layout.sizeOf(box("abcdefghijklmnopqrstuvwxy")).w, m.advance);
  }
}

}  // namespace
