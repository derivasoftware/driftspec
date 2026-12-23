// @verifies VER-00382-1
#include <gtest/gtest.h>

#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/theme/Theme.hpp"
#include "drift/core/theme/Writers.hpp"
#include "drift/core/viewer/ViewerPalette.hpp"
#include "drift/ds/render/Look.hpp"
#include "drift/ds/theme/DrawingPalette.hpp"

namespace {

// driftspec's look through driftcore's theme (REQ-00332-1, REQ-00333-1, DS-490, DS-495): the drawings and the viewer
// wear the playground's palette. Integration tests: driftspec's Look handed to driftcore's Theme and its writers.

/// A drawing looks as the playground draws it (REQ-00332-1, DS-490): each drawing token is the playground's colour its
/// rules gave that token, light and dark, and a container the panel 45% over the background.
TEST(TestDrawnAsThePlayground, EachDrawingTokenIsThePlaygroundsColour) {
  const drift::ds::render::Look look;
  const drift::core::theme::Theme& theme = look.theme();
  const auto playground = [&theme](const std::string& name) {
    for (const auto& t : theme.page("playground"))
      if (t.name == name) return t;
    throw std::logic_error(name);
  };
  for (const auto& [drawn, from] : std::vector<std::pair<std::string, std::string>>{{"text", "fg"},
                                                                                    {"stroke", "rule"},
                                                                                    {"edge", "rule"},
                                                                                    {"box-fill", "panel"},
                                                                                    {"head-class", "panel"},
                                                                                    {"badge-class", "k-class"},
                                                                                    {"badge-function", "muted"},
                                                                                    {"type", "s-ty"},
                                                                                    {"param", "s-pn"},
                                                                                    {"punct", "muted"},
                                                                                    {"vis-public", "v-pub"},
                                                                                    {"container-stroke", "line"},
                                                                                    {"line-requirement", "c-req"}}) {
    EXPECT_EQ(theme.token(drawn).light, playground(from).light) << drawn;
    EXPECT_EQ(theme.token(drawn).dark, playground(from).dark) << drawn;
  }
  EXPECT_EQ(theme.token("container-fill").light, "#f6f6f6");  // #ffffff 45% over #eeeeee
  EXPECT_EQ(theme.token("container-fill").dark, "#1b1b1b");   // #202020 45% over #171717
}

// The viewer's colours are driftcore's to write (viewer::ViewerPalette, DS-1186); ds holds them to the playground's,
// role for role, light and dark (REQ-00333-1): a playground colour changed without driftcore's fails here.
// @verifies VER-00383-1
TEST(TestViewedAsThePlayground, EachViewerTokenIsThePlaygroundsColour) {
  const drift::ds::render::Look look;
  const drift::core::theme::Theme& theme = look.theme();
  const std::map<std::string, std::vector<drift::core::theme::Token>> core = drift::core::viewer::ViewerPalette::pages();
  const auto on = [&theme, &core](const std::string& page, const std::string& name) {
    for (const auto& t : page == "viewer" ? core.at("viewer") : theme.page(page))
      if (t.name == name) return t;
    throw std::logic_error(name);
  };
  for (const auto& want : drift::ds::theme::DrawingPalette::viewerAsThePlayground()) {  // every role, tints mixed
    EXPECT_EQ(on("viewer", want.name).light, want.light) << want.name;
    EXPECT_EQ(on("viewer", want.name).dark, want.dark) << want.name << " dark";
  }
  for (const auto& [viewer, from] : std::vector<std::pair<std::string, std::string>>{{"bg", "bg"},
                                                                                     {"panel", "panel"},
                                                                                     {"fg", "fg"},
                                                                                     {"line", "line"},
                                                                                     {"rule", "rule"},
                                                                                     {"accent", "brand"},
                                                                                     {"hue-1", "k-class"},
                                                                                     {"hue-2", "k-interface"},
                                                                                     {"v-pub", "v-pub"},
                                                                                     {"v-priv", "v-priv"},
                                                                                     {"s-ty", "s-ty"},
                                                                                     {"ok", "c-req"}}) {
    EXPECT_EQ(on("viewer", viewer).light, on("playground", from).light) << viewer;
    EXPECT_EQ(on("viewer", viewer).dark, on("playground", from).dark) << viewer;
  }
  EXPECT_EQ(on("viewer", "pkg").light, "#f6f6f6");  // the panel 45% over the background, as a drawing's container
  EXPECT_EQ(on("viewer", "pkg").dark, "#1b1b1b");
}

/// A drawing's own stylesheet underlines a card's name in its kind's colour, two wide (REQ-00332-1, DS-490).
TEST(TestDrawnAsThePlayground, ACardsNameIsUnderlinedInItsKindsColour) {
  const drift::ds::render::Look look;
  const drift::core::theme::Theme& theme = look.theme();
  const std::string css = drift::core::theme::SvgStyleSheet().write(theme);
  EXPECT_NE(css.find(".pr-box .pr-header + .pr-sep { stroke-width: 2; stroke: var(--pr-badge-class); }"), std::string::npos);
  EXPECT_NE(css.find(".pr-classifier-interface .pr-header + .pr-sep { stroke: var(--pr-badge-interface); }"), std::string::npos);
  EXPECT_NE(css.find("--pr-line-requirement: " + theme.token("line-requirement").light), std::string::npos);
  EXPECT_NE(css.find("--pr-box-fill: " + theme.page("playground")[2].light), std::string::npos);  // the panel
}

}  // namespace
