#include "ds/theme/DrawingPalette.hpp"

#include <map>
#include <string>
#include <vector>

#include "ds/theme/Theme.hpp"
#include "ds/theme/Writers.hpp"

namespace ds {
namespace theme {

namespace {

std::vector<drift::core::theme::Token> core(const std::vector<Token>& tokens) {
  std::vector<drift::core::theme::Token> out;
  out.reserve(tokens.size());
  for (const auto& t : tokens) out.push_back({t.name, t.light, t.dark});
  return out;
}

}  // namespace

// DriftSpec's look has one source, ds's theme (CST-00012-1): its values (Theme.cpp, the playground's, DS-490 and
// DS-495) and where each goes (Writers.cpp), handed to driftcore as they are. When the theme is driftcore's (M5), the
// values move here.
drift::core::theme::Palette DrawingPalette::made() {
  const Theme theme;
  std::map<std::string, std::vector<drift::core::theme::Token>> pages;
  for (const char* page : {"viewer", "viewer-night", "live", "playground", "design-page"}) pages[page] = core(theme.page(page));
  return drift::core::theme::Palette(
      core(theme.tokens()), std::move(pages), SvgStyleSheet::kStylesheet,
      // each kind's badge in a terminal (DS-441), as the badge roles of ds's terminal; a box that names no classifier is a class
      {{"class", "34"},
       {"", "34"},
       {"interface", "35"},
       {"enum", "32"},
       {"dataclass", "33"},
       {"function", "2"},
       {"requirement", "35"},
       {"verification", "32"},
       {"constraint", "33"}},
      "35", {"", "class"},  // an abstract class, named or not, wears the abstract badge
      {{"viewer", ViewerVariables::kStylesheet},
       {"viewer-night", ViewerNightVariables::kStylesheet},
       {"live", LivePageVariables::kStylesheet},
       {"playground", PlaygroundVariables::kStylesheet},
       {"design-page", DesignPageVariables::kStylesheet}});
}

DrawingPalette::DrawingPalette() : palette_(made()) {}

}  // namespace theme
}  // namespace ds
