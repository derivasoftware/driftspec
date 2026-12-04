#include "drift/ds/theme/DrawingPalette.hpp"

#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace drift {
namespace ds {
namespace theme {

namespace {

using drift::core::theme::Token;

// ---- the values: each drawing token, light and dark (DS-393), the ones a drawing takes from the playground set below
std::vector<Token> drawingTokens() {
  return {
      {"text", "#1e293b", "#e2e8f0"},
      {"muted", "#64748b", "#94a3b8"},
      {"stroke", "#64748b", "#94a3b8"},
      {"edge", "#64748b", "#94a3b8"},
      {"box-fill", "#ffffff", "#1e293b"},
      {"container-fill", "#f8fafc", "#0f172a"},
      {"container-stroke", "#94a3b8", "#64748b"},
      {"note-fill", "#fffbeb", "#3b3418"},
      {"note-stroke", "#fcd34d", "#a16207"},
      {"head-class", "#eef2ff", "#312e81"},
      {"head-interface", "#ecfdf5", "#064e3b"},
      {"head-enum", "#fff7ed", "#78350f"},
      {"head-function", "#f1f5f9", "#334155"},
      {"head-abstract", "#f5f3ff", "#4c1d95"},
      {"badge-class", "#4f46e5", "#a5b4fc"},
      {"badge-interface", "#be185d", "#f9a8d4"},
      {"badge-enum", "#047857", "#6ee7b7"},
      {"badge-function", "#475569", "#cbd5e1"},
      {"badge-abstract", "#7c3aed", "#c4b5fd"},
      {"badge-dataclass", "#b45309", "#fcd34d"},
      {"badge-requirement", "#475569", "#cbd5e1"},
      {"badge-verification", "#059669", "#6ee7b7"},
      {"badge-constraint", "#d97706", "#fcd34d"},
      {"name", "#0f172a", "#f8fafc"},
      {"type", "#2563eb", "#7dd3fc"},
      {"param", "#475569", "#cbd5e1"},
      {"punct", "#94a3b8", "#64748b"},
      {"vis-public", "#16a34a", "#4ade80"},
      {"vis-private", "#dc2626", "#f87171"},
      {"vis-protected", "#d97706", "#fbbf24"},
      {"vis-package", "#2563eb", "#60a5fa"},
      {"port-in", "#2563eb", "#60a5fa"},
      {"port-out", "#c2730a", "#fbbf24"},
      {"focus", "#c2730a", "#fbbf24"},
      {"dimmed", ".25", ".3"},
      {"stroke-width", "1", ""},
      {"container-stroke-width", "1", ""},
      {"edge-width", "1", ""},
      {"edge-hit", "12", ""},
      {"added", "#15803d", "#4ade80"},
      {"removed", "#b91c1c", "#f87171"},
      {"changed", "#b45309", "#fbbf24"},
      {"renamed", "#1d4ed8", "#93c5fd"},
      {"frame-alt", "#4338ca", "#a5b4fc"},
      {"frame-loop", "#047857", "#6ee7b7"},
      {"frame-opt", "#b45309", "#fcd34d"},
      {"frame-other", "#334155", "#cbd5e1"},
      {"line-requirement", "", ""},  // the line under an artefact's name, in its kind's colour (DS-490): set below
      {"line-constraint", "", ""},
      {"line-usecase", "", ""},
      {"line-verification", "", ""},
  };
}

// ---- each page's tokens, light and dark: the viewer's set below from the playground's
std::map<std::string, std::vector<Token>> pageTokens() {
  return {
      {"viewer",
       {
           {"bg", "#f6f4ef", "#151618"},
           {"panel", "#fffdf8", "#1d1f22"},
           {"fg", "#1d1c1a", "#e8e6e1"},
           {"muted", "#6b675f", "#9a968d"},
           {"line", "#d6d0c3", "#3a3d42"},
           {"soft", "#ece8de", "#26292d"},
           {"accent", "#2f5d8a", "#7fb0e0"},
           {"accent-soft", "#d6e4f2", "#203a55"},
           {"req", "#8a4b2f", "#e3a27f"},
           {"req-soft", "#f3e3d8", "#3a271d"},
           {"priv", "#8c8579", "#857f75"},
           {"pkg", "#efe9dc", "#1a1c1f"},
           {"mod", "#f8f5ee", "#212427"},
           {"ifc", "#e3edf7", "#1c2a37"},
           {"k-class", "#4f46e5", "#a5b4fc"},
           {"k-function", "#475569", "#cbd5e1"},
           {"k-dataclass", "#b45309", "#fcd34d"},
           {"k-enum", "#047857", "#6ee7b7"},
           {"k-interface", "#be185d", "#f9a8d4"},
           {"k-abstract", "#7c3aed", "#c4b5fd"},
           {"ok", "#2f8a4a", "#6cc68a"},
           {"warn", "#d9822b", "#f0a35a"},
           {"bad", "#c0392b", "#f07a6a"},
           {"r-owns", "#c2185b", "#f06292"},
           {"r-agg", "#00838f", "#4dd0e1"},
           {"r-uses", "#5c6bc0", "#9fa8da"},
           {"r-calls", "#c62828", "#ef7f7f"},
           {"rule", "", ""},
           {"r-inherits", "", ""},
           {"r-has", "", ""},
           {"r-refers", "", ""},
           {"v-pub", "", ""},
           {"v-prot", "", ""},
           {"v-priv", "", ""},
           {"s-ty", "", ""},
           {"s-pn", "", ""},
           {"you", "#2f62c9", ""},
           {"shadow", "rgba(0,0,0,.18)", ""},
           {"shadow-pop", "rgba(0,0,0,.2)", ""},
           {"shadow-soft", "rgba(0,0,0,.12)", ""},
       }},
      {"viewer-night",
       {
           {"bg", "#0e1116", ""},
           {"panel", "#161b22", ""},
           {"fg", "#e6edf3", ""},
           {"muted", "#8b949e", ""},
           {"line", "#30363d", ""},
           {"soft", "#1f242c", ""},
           {"accent", "#58a6ff", ""},
           {"accent-soft", "#1b2b44", ""},
           {"req", "#f0a07a", ""},
           {"req-soft", "#3a2418", ""},
           {"priv", "#7d8590", ""},
           {"pkg", "#12161c", ""},
           {"mod", "#181d24", ""},
           {"ifc", "#15263a", ""},
           {"k-class", "#a5b4fc", ""},
           {"k-function", "#cbd5e1", ""},
           {"k-dataclass", "#fcd34d", ""},
           {"k-enum", "#6ee7b7", ""},
           {"k-interface", "#f9a8d4", ""},
           {"k-abstract", "#c4b5fd", ""},
           {"r-owns", "#f778ba", ""},
           {"r-agg", "#39c5cf", ""},
           {"r-uses", "#a5b4fc", ""},
           {"r-calls", "#ff7b72", ""},
           {"ok", "#3fb950", ""},
           {"warn", "#f0883e", ""},
           {"bad", "#ff7b72", ""},
           {"rule", "#6e7681", ""},
           {"r-inherits", "#d2a8ff", ""},
           {"r-has", "#e3b341", ""},
           {"r-refers", "#39c5cf", ""},
           {"v-pub", "#3fb950", ""},
           {"v-prot", "#d29922", ""},
           {"v-priv", "#ff7b72", ""},
           {"s-ty", "#4ec9b0", ""},
           {"s-pn", "#9cdcfe", ""},
           {"you", "#2f62c9", ""},
           {"shadow", "rgba(0,0,0,.18)", ""},
           {"shadow-pop", "rgba(0,0,0,.2)", ""},
           {"shadow-soft", "rgba(0,0,0,.12)", ""},
       }},
      {"live",
       {
           {"bg", "#f4f6f8", "#12161b"},
           {"panel", "#fff", "#1a2027"},
           {"fg", "#1b2129", "#e4e9ef"},
           {"muted", "#5a6573", "#9aa6b4"},
           {"line", "#d5dbe2", "#2f3943"},
           {"accent", "#d9822b", "#f0a35a"},
           {"ok", "#2f8a4a", "#6cc68a"},
           {"err", "#c2410c", "#f08a5d"},
           {"warn", "#a16207", "#e3b341"},
           {"info", "#0e7490", "#5cc8d9"},
           {"sel", "#2f62c9", "#7aa2f2"},
           {"on-sel", "#fff", ""},
       }},
      {"playground",
       {
           {"page", "#f7f7f7", "#111111"},
           {"bg", "#eeeeee", "#171717"},
           {"panel", "#ffffff", "#202020"},
           {"raised", "#ffffff", "#2a2a2a"},
           {"line", "#dcdcdc", "#333333"},
           {"rule", "#9a9a9a", "#5a5a5a"},
           {"fg", "#1d1d1d", "#e9e9e9"},
           {"muted", "#6a6a6a", "#929292"},
           {"faint", "#9e9e9e", "#676767"},
           {"soft", "#f2f2f2", "#2a2a2a"},
           {"accent", "#1d1d1d", "#e9e9e9"},
           {"c-req", "#168a4d", "#4fd08a"},
           {"c-cst", "#7a3fd6", "#b58cff"},
           {"c-rule", "#a47a00", "#f0cd3c"},
           {"c-seq", "#1f6fd6", "#5aa9ff"},
           {"c-state", "#0b8794", "#36c9d6"},
           {"c-fail", "#cf4a14", "#ff8552"},
           {"k-class", "#4f46e5", "#a5b4fc"},
           {"k-interface", "#be185d", "#f9a8d4"},
           {"k-dataclass", "#b45309", "#fcd34d"},
           {"k-enum", "#047857", "#6ee7b7"},
           {"k-function", "#475569", "#cbd5e1"},
           {"k-abstract", "#7c3aed", "#c4b5fd"},
           {"s-fn", "#795e26", "#dcdcaa"},
           {"s-pn", "#001080", "#9cdcfe"},
           {"s-ty", "#267f99", "#4ec9b0"},
           {"s-kw", "#af00db", "#c586c0"},
           {"s-str", "#a31515", "#ce9178"},
           {"v-pub", "#1e8e3e", "#56c271"},
           {"v-prot", "#a67c00", "#e6c84a"},
           {"v-priv", "#d1343f", "#f0616d"},
           {"r-inherits", "#6b46c1", "#c9a8ff"},
           {"r-has", "#9a6b00", "#ffd166"},
           {"r-refers", "#0f766e", "#6fd6c4"},
           {"r-uses", "#1d5fbf", "#8fbcff"},
           {"brand", "#6B3FB8", "#B79CF0"},
           {"on-brand", "#ffffff", "#151618"},
           {"coach", "#6b3fb8", "#b79cf0"},
           {"on-coach", "#f6f4ef", "#151618"},
           {"shadow-card", "rgba(0,0,0,.22)", "rgba(0,0,0,.55)"},
           {"shadow-float", "", "rgba(0,0,0,.35)"},
           {"eye", "", "#fff"},
           {"pupil", "", "#151618"},
       }},
      {"design-page",
       {
           {"bg", "#eef1ee", "#0f1614"},
           {"panel", "#fbfcfa", "#161f1c"},
           {"ink", "#18211e", "#e4ebe7"},
           {"muted", "#5d6b65", "#93a39c"},
           {"rule", "#cfd7d1", "#2b3833"},
           {"accent", "#0b6e69", "#58c4b8"},
           {"accent-soft", "#d5ebe7", "#1b3a36"},
           {"mark", "#fdf0c4", "#4a3f14"},
           {"warn", "#a8530a", "#e5a15e"},
           {"kw", "#7a3e9d", "#c79bf0"},
           {"ty", "#0b6e69", "#58c4b8"},
           {"id", "#a8530a", "#e5a15e"},
           {"cm", "#7a8880", "#7d8d86"},
           {"st", "#2f6f3e", "#8fce9d"},
           {"ar", "#5d6b65", "#93a39c"},
       }},
  };
}

/// a colour `share` of the way from `under` to `over`, as CSS's color-mix(in srgb, over share%, under) gives it
std::string mixed(const std::string& over, const std::string& under, double share) {
  const auto rgb = [](const std::string& hex) {
    const std::uint32_t v = static_cast<std::uint32_t>(std::stoul(hex.substr(1), nullptr, 16));
    return std::vector<double>{double(v >> 16 & 0xff), double(v >> 8 & 0xff), double(v & 0xff)};
  };
  const auto a = rgb(over), b = rgb(under);
  char out[8];
  std::snprintf(out, sizeof out, "#%02x%02x%02x", int(a[0] * share + b[0] * (1 - share) + .5), int(a[1] * share + b[1] * (1 - share) + .5),
                int(a[2] * share + b[2] * (1 - share) + .5));
  return out;
}

// a drawing looks as the playground draws it (DS-490): each of its tokens is the playground's colour its own rules gave
// that token, so the playground's palette is the one source of both and a drawing carries the look on any page
void drawnAsThePlayground(std::vector<Token>& tokens_, const std::map<std::string, std::vector<Token>>& pages_) {
  const std::vector<Token>& p = pages_.at("playground");
  const auto of = [&p](const std::string& name) -> const Token& {
    for (const auto& t : p)
      if (t.name == name) return t;
    throw std::logic_error("the playground's palette has no token " + name);
  };
  const std::vector<std::pair<std::string, std::string>> as{
      {"text", "fg"},
      {"muted", "muted"},
      {"stroke", "rule"},
      {"edge", "rule"},
      {"box-fill", "panel"},
      {"container-stroke", "line"},
      {"note-fill", "raised"},
      {"note-stroke", "line"},
      {"head-class", "panel"},
      {"head-interface", "panel"},
      {"head-enum", "panel"},
      {"head-function", "panel"},
      {"head-abstract", "panel"},
      {"badge-class", "k-class"},
      {"badge-interface", "k-interface"},
      {"badge-enum", "k-enum"},
      {"badge-function", "muted"},
      {"badge-abstract", "k-class"},
      {"badge-dataclass", "k-dataclass"},
      {"name", "fg"},
      {"type", "s-ty"},
      {"param", "s-pn"},
      {"punct", "muted"},
      {"vis-public", "v-pub"},
      {"vis-protected", "v-prot"},
      {"vis-private", "v-priv"},
      {"vis-package", "muted"},
      {"line-requirement", "c-req"},
      {"line-constraint", "c-cst"},
      {"line-usecase", "c-state"},
      {"line-verification", "c-seq"},
  };
  for (const auto& a : as)
    for (auto& t : tokens_)
      if (t.name == a.first) {
        const Token& from = of(a.second);
        t.light = from.light;
        t.dark = from.dark;
      }
  // a container: the panel 45% over the background, as the playground mixes it
  for (auto& t : tokens_)
    if (t.name == "container-fill") {
      t.light = mixed(of("panel").light, of("bg").light, .45);
      t.dark = mixed(of("panel").dark, of("bg").dark, .45);
    }
}

// the viewer looks as the playground (DS-495): each of its tokens is the playground's colour for the same role, a
// container's and a soft tint mixed from it as the playground mixes them, so one palette dresses both pages
void viewedAsThePlayground(std::map<std::string, std::vector<Token>>& pages_) {
  const std::vector<Token>& p = pages_.at("playground");
  const auto of = [&p](const std::string& name) -> const Token& {
    for (const auto& t : p)
      if (t.name == name) return t;
    throw std::logic_error("the playground's palette has no token " + name);
  };
  const auto both = [&](const std::string& over, const std::string& under, double share) {
    return Token{"", mixed(of(over).light, of(under).light, share), mixed(of(over).dark, of(under).dark, share)};
  };
  const std::vector<std::pair<std::string, Token>> as{
      {"bg", of("bg")},
      {"panel", of("panel")},
      {"fg", of("fg")},
      {"muted", of("muted")},
      {"line", of("line")},
      {"soft", of("soft")},
      {"accent", of("brand")},
      {"accent-soft", both("brand", "panel", .18)},
      {"req", of("c-req")},
      {"req-soft", both("c-req", "panel", .15)},
      {"priv", of("faint")},
      {"pkg", both("panel", "bg", .45)},
      {"mod", both("panel", "bg", .75)},
      {"ifc", of("panel")},
      {"k-class", of("k-class")},
      {"k-function", of("k-function")},
      {"k-dataclass", of("k-dataclass")},
      {"k-enum", of("k-enum")},
      {"k-interface", of("k-interface")},
      {"k-abstract", of("k-abstract")},
      {"ok", of("c-req")},
      {"warn", of("c-rule")},
      {"bad", of("v-priv")},
      {"r-owns", of("r-has")},
      {"r-agg", of("r-refers")},
      {"r-uses", of("r-uses")},
      {"r-calls", of("c-fail")},
      {"rule", of("rule")},
      {"r-inherits", of("r-inherits")},
      {"r-has", of("r-has")},
      {"r-refers", of("r-refers")},
      {"v-pub", of("v-pub")},
      {"v-prot", of("v-prot")},
      {"v-priv", of("v-priv")},
      {"s-ty", of("s-ty")},
      {"s-pn", of("s-pn")},
      {"you", of("brand")},
  };
  for (auto& t : pages_.at("viewer"))
    for (const auto& a : as)
      if (t.name == a.first) {
        t.light = a.second.light;
        t.dark = a.second.dark;
      }
}

// ---- where each value goes, page by page: the stylesheets driftcore's theme fills with the values above
// The stylesheet of plantuml-render's engine (shared.ts STYLE): one theming contract. Where each value goes; the values
// are the theme's.
// The dark palette is taken by a drawing inside a page and by a drawing that is the document itself, opened on its own
// or used as an image, where no element is above it (DS-861).
const char* const kDrawing = R"CSS(
  .pr-diagram { font-family: var(--pr-font, {{font-family}}); font-size: {{font-size}}px;
    --pr-text: {{text}}; --pr-muted: {{muted}}; --pr-stroke: {{stroke}}; --pr-edge: {{edge}}; --pr-box-fill: {{box-fill}}; --pr-container-fill: {{container-fill}}; --pr-container-stroke: {{container-stroke}};
    --pr-note-fill: {{note-fill}}; --pr-note-stroke: {{note-stroke}}; --pr-head-class: {{head-class}}; --pr-head-interface: {{head-interface}}; --pr-head-enum: {{head-enum}}; --pr-head-function: {{head-function}}; --pr-head-abstract: {{head-abstract}};
    --pr-badge-class: {{badge-class}}; --pr-badge-interface: {{badge-interface}}; --pr-badge-enum: {{badge-enum}}; --pr-badge-function: {{badge-function}}; --pr-badge-abstract: {{badge-abstract}}; --pr-badge-dataclass: {{badge-dataclass}}; --pr-badge-requirement: {{badge-requirement}}; --pr-badge-verification: {{badge-verification}}; --pr-badge-constraint: {{badge-constraint}};
    --pr-name: {{name}}; --pr-type: {{type}}; --pr-param: {{param}}; --pr-punct: {{punct}};
    --pr-vis-public: {{vis-public}}; --pr-vis-private: {{vis-private}}; --pr-vis-protected: {{vis-protected}}; --pr-vis-package: {{vis-package}};
    --pr-port-in: {{port-in}}; --pr-port-out: {{port-out}}; --pr-focus: {{focus}}; --pr-dimmed: {{dimmed}};
    --pr-stroke-width: {{stroke-width}}; --pr-container-stroke-width: {{container-stroke-width}}; --pr-edge-width: {{edge-width}}; --pr-edge-hit: {{edge-hit}};
    --pr-line-requirement: {{line-requirement}}; --pr-line-constraint: {{line-constraint}}; --pr-line-usecase: {{line-usecase}}; --pr-line-verification: {{line-verification}}; }
  @media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) .pr-diagram, .pr-diagram:root:not([data-theme="light"]) { --pr-text: {{text:dark}}; --pr-muted: {{muted:dark}}; --pr-stroke: {{stroke:dark}}; --pr-edge: {{edge:dark}}; --pr-box-fill: {{box-fill:dark}}; --pr-container-fill: {{container-fill:dark}}; --pr-container-stroke: {{container-stroke:dark}};
    --pr-note-fill: {{note-fill:dark}}; --pr-note-stroke: {{note-stroke:dark}}; --pr-head-class: {{head-class:dark}}; --pr-head-interface: {{head-interface:dark}}; --pr-head-enum: {{head-enum:dark}}; --pr-head-function: {{head-function:dark}}; --pr-head-abstract: {{head-abstract:dark}};
    --pr-badge-class: {{badge-class:dark}}; --pr-badge-interface: {{badge-interface:dark}}; --pr-badge-enum: {{badge-enum:dark}}; --pr-badge-function: {{badge-function:dark}}; --pr-badge-abstract: {{badge-abstract:dark}}; --pr-badge-dataclass: {{badge-dataclass:dark}}; --pr-badge-requirement: {{badge-requirement:dark}}; --pr-badge-verification: {{badge-verification:dark}}; --pr-badge-constraint: {{badge-constraint:dark}};
    --pr-name: {{name:dark}}; --pr-type: {{type:dark}}; --pr-param: {{param:dark}}; --pr-punct: {{punct:dark}}; --pr-vis-public: {{vis-public:dark}}; --pr-vis-private: {{vis-private:dark}}; --pr-vis-protected: {{vis-protected:dark}}; --pr-vis-package: {{vis-package:dark}}; --pr-port-in: {{port-in:dark}}; --pr-port-out: {{port-out:dark}}; --pr-focus: {{focus:dark}}; --pr-dimmed: {{dimmed:dark}}; --pr-line-requirement: {{line-requirement:dark}}; --pr-line-constraint: {{line-constraint:dark}}; --pr-line-usecase: {{line-usecase:dark}}; --pr-line-verification: {{line-verification:dark}}; } }
  [data-theme="dark"] .pr-diagram { --pr-text: {{text:dark}}; --pr-muted: {{muted:dark}}; --pr-stroke: {{stroke:dark}}; --pr-edge: {{edge:dark}}; --pr-box-fill: {{box-fill:dark}}; --pr-container-fill: {{container-fill:dark}}; --pr-container-stroke: {{container-stroke:dark}};
    --pr-note-fill: {{note-fill:dark}}; --pr-note-stroke: {{note-stroke:dark}}; --pr-head-class: {{head-class:dark}}; --pr-head-interface: {{head-interface:dark}}; --pr-head-enum: {{head-enum:dark}}; --pr-head-function: {{head-function:dark}}; --pr-head-abstract: {{head-abstract:dark}};
    --pr-badge-class: {{badge-class:dark}}; --pr-badge-interface: {{badge-interface:dark}}; --pr-badge-enum: {{badge-enum:dark}}; --pr-badge-function: {{badge-function:dark}}; --pr-badge-abstract: {{badge-abstract:dark}}; --pr-badge-dataclass: {{badge-dataclass:dark}}; --pr-badge-requirement: {{badge-requirement:dark}}; --pr-badge-verification: {{badge-verification:dark}}; --pr-badge-constraint: {{badge-constraint:dark}};
    --pr-name: {{name:dark}}; --pr-type: {{type:dark}}; --pr-param: {{param:dark}}; --pr-punct: {{punct:dark}}; --pr-vis-public: {{vis-public:dark}}; --pr-vis-private: {{vis-private:dark}}; --pr-vis-protected: {{vis-protected:dark}}; --pr-vis-package: {{vis-package:dark}}; --pr-port-in: {{port-in:dark}}; --pr-port-out: {{port-out:dark}}; --pr-focus: {{focus:dark}}; --pr-dimmed: {{dimmed:dark}}; --pr-line-requirement: {{line-requirement:dark}}; --pr-line-constraint: {{line-constraint:dark}}; --pr-line-usecase: {{line-usecase:dark}}; --pr-line-verification: {{line-verification:dark}}; }
  .pr-diagram text { fill: var(--pr-text); }
  .pr-diagram rect, .pr-diagram line.pr-sep { shape-rendering: crispEdges; }
  .pr-diagram rect, .pr-diagram path, .pr-diagram line { vector-effect: non-scaling-stroke; }
  .pr-diagram .pr-box > rect { fill: var(--pr-box-fill); stroke: var(--pr-stroke); stroke-width: var(--pr-stroke-width); }
  .pr-diagram .pr-head { fill: var(--pr-head-class); stroke: none; }
  .pr-diagram .pr-classifier-interface .pr-head { fill: var(--pr-head-interface); }
  .pr-diagram .pr-classifier-enum .pr-head { fill: var(--pr-head-enum); }
  .pr-diagram .pr-abstract .pr-head { fill: var(--pr-head-abstract); }
  .pr-diagram .pr-classifier-requirement .pr-head { fill: var(--pr-head-function); }
  .pr-diagram .pr-classifier-requirement .pr-badge { fill: var(--pr-badge-requirement); }
  .pr-diagram .pr-classifier-verification .pr-head { fill: var(--pr-head-interface); }
  .pr-diagram .pr-classifier-verification .pr-badge { fill: var(--pr-badge-verification); }
  .pr-diagram .pr-classifier-constraint .pr-head { fill: var(--pr-head-enum); }
  .pr-diagram .pr-classifier-constraint .pr-badge { fill: var(--pr-badge-constraint); }
  .pr-diagram .pr-badge { fill: var(--pr-badge-class); }
  .pr-diagram .pr-classifier-interface .pr-badge { fill: var(--pr-badge-interface); }
  .pr-diagram .pr-classifier-enum .pr-badge { fill: var(--pr-badge-enum); }
  .pr-diagram .pr-classifier-dataclass .pr-badge { fill: var(--pr-badge-dataclass); }
  .pr-diagram .pr-abstract .pr-badge { fill: var(--pr-badge-abstract); }
  .pr-diagram .pr-badge-text { fill: var(--pr-box-fill); font-size: 9.5px; font-weight: 700; }
  .pr-diagram .pr-offered .pr-badge-text { font-size: 8.5px; }
  .pr-diagram .pr-classifier-function .pr-badge { fill: var(--pr-badge-function); }
  .pr-diagram .pr-header { font-weight: 700; fill: var(--pr-name); }
  .pr-diagram .pr-abstract .pr-header { font-style: italic; }
  .pr-diagram .pr-stereo { fill: var(--pr-muted); font-size: 10.5px; }
  .pr-diagram .pr-sep { stroke: var(--pr-stroke); }
  .pr-diagram .pr-box .pr-header + .pr-sep { stroke-width: 2; stroke: var(--pr-badge-class); }
  .pr-diagram .pr-classifier-interface .pr-header + .pr-sep { stroke: var(--pr-badge-interface); }
  .pr-diagram .pr-classifier-dataclass .pr-header + .pr-sep { stroke: var(--pr-badge-dataclass); }
  .pr-diagram .pr-classifier-enum .pr-header + .pr-sep { stroke: var(--pr-badge-enum); }
  .pr-diagram .pr-classifier-namespace .pr-header + .pr-sep { stroke: var(--pr-stroke); stroke-width: 1; }
  .pr-diagram .pr-classifier-requirement .pr-header + .pr-sep { stroke: var(--pr-line-requirement); }
  .pr-diagram .pr-classifier-constraint .pr-header + .pr-sep { stroke: var(--pr-line-constraint); }
  .pr-diagram .pr-classifier-usecase .pr-header + .pr-sep { stroke: var(--pr-line-usecase); }
  .pr-diagram .pr-classifier-verification .pr-header + .pr-sep { stroke: var(--pr-line-verification); }
  .pr-diagram .pr-name { fill: var(--pr-name); }
  .pr-diagram .pr-type { fill: var(--pr-type); }
  .pr-diagram .pr-param { fill: var(--pr-param); }
  .pr-diagram .pr-punct { fill: var(--pr-punct); }
  .pr-diagram .pr-static { text-decoration: underline; }
  .pr-diagram .pr-abstract-member { font-style: italic; }
  .pr-diagram .pr-vis-public { fill: var(--pr-vis-public); }
  .pr-diagram .pr-vis-private { fill: var(--pr-vis-private); }
  .pr-diagram .pr-vis-protected { fill: var(--pr-vis-protected); }
  .pr-diagram .pr-vis-package { fill: var(--pr-vis-package); }
  .pr-diagram .pr-container > rect { fill: var(--pr-container-fill); stroke: var(--pr-container-stroke); stroke-width: var(--pr-container-stroke-width); }
  .pr-diagram .pr-container > .pr-header { fill: var(--pr-muted); font-weight: 600; font-size: 11px; letter-spacing: .4px; }
  .pr-diagram .pr-note path { fill: var(--pr-note-fill); stroke: var(--pr-note-stroke); }
  .pr-diagram .pr-notice rect { fill: var(--pr-container-fill); stroke: var(--pr-muted); stroke-dasharray: 5 3; }
  .pr-diagram .pr-notice text { fill: var(--pr-muted); font-style: italic; }
  .pr-diagram .pr-edge { stroke: var(--pr-edge); stroke-width: var(--pr-edge-width); fill: none; pointer-events: none; }
  .pr-diagram .pr-edge-hit { stroke: transparent; stroke-width: var(--pr-edge-hit, 12); fill: none; pointer-events: stroke; }
  .pr-diagram .pr-edge-realization, .pr-diagram .pr-edge-dependency, .pr-diagram .pr-edge-attachment { stroke-dasharray: 6 4; }
  .pr-diagram .pr-edge-label { fill: var(--pr-muted); font-size: 11px; paint-order: stroke; stroke: var(--pr-box-fill); stroke-width: 3px; stroke-linejoin: round; }
  .pr-diagram marker path { fill: var(--pr-box-fill); stroke: var(--pr-edge); }
  .pr-diagram marker .pr-filled { fill: var(--pr-edge); }
  .pr-diagram marker .pr-open { fill: none; }
  .pr-diagram { --pr-added: {{added}}; --pr-removed: {{removed}}; --pr-changed: {{changed}}; --pr-renamed: {{renamed}}; }
  @media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) .pr-diagram, .pr-diagram:root:not([data-theme="light"]) { --pr-added: {{added:dark}}; --pr-removed: {{removed:dark}}; --pr-changed: {{changed:dark}}; --pr-renamed: {{renamed:dark}}; } }
  [data-theme="dark"] .pr-diagram { --pr-added: {{added:dark}}; --pr-removed: {{removed:dark}}; --pr-changed: {{changed:dark}}; --pr-renamed: {{renamed:dark}}; }
  .pr-diagram .pr-change-added > rect { stroke: var(--pr-added); stroke-width: 2; }
  .pr-diagram .pr-change-added .pr-header { fill: var(--pr-added); }
  .pr-diagram .pr-change-removed > rect { stroke: var(--pr-removed); stroke-dasharray: 5 3; }
  .pr-diagram .pr-change-removed text { fill: var(--pr-removed); opacity: .8; }
  .pr-diagram .pr-change-removed .pr-head { fill: none; }
  .pr-diagram .pr-change-changed > rect { stroke: var(--pr-changed); stroke-width: 2; }
  .pr-diagram .pr-change-changed .pr-header { fill: var(--pr-changed); }
  .pr-diagram .pr-change-renamed > rect { stroke: var(--pr-renamed); stroke-width: 2; }
  .pr-diagram .pr-change-renamed .pr-header { fill: var(--pr-renamed); }
  .pr-diagram .pr-edge-change-added { stroke: var(--pr-added); stroke-width: 2; }
  .pr-diagram .pr-edge-change-removed { stroke: var(--pr-removed); stroke-dasharray: 3 3; }
  .pr-diagram .pr-edge-change-added + text, .pr-diagram .pr-edge-change-removed + text { font-weight: 700; }
  .pr-diagram .pr-edge-change-changed { stroke: var(--pr-changed); stroke-width: 2; } .pr-diagram .pr-edge-change-renamed { stroke: var(--pr-renamed); stroke-width: 2; }
)CSS";

// viewer/scene.html: where each value of the page goes; the values are the theme's.
const char* const kViewer = R"CSS(:root{
  --bg:{{bg}};--panel:{{panel}};--fg:{{fg}};--muted:{{muted}};--line:{{line}};--soft:{{soft}};
  --accent:{{accent}};--accent-soft:{{accent-soft}};--req:{{req}};--req-soft:{{req-soft}};
  --priv:{{priv}};--pkg:{{pkg}};--mod:{{mod}};--ifc:{{ifc}};
  --k-class:{{k-class}};--k-function:{{k-function}};--k-dataclass:{{k-dataclass}};--k-enum:{{k-enum}};--k-interface:{{k-interface}};--k-abstract:{{k-abstract}};--ok:{{ok}};--warn:{{warn}};--bad:{{bad}};
  --r-owns:{{r-owns}};--r-agg:{{r-agg}};--r-uses:{{r-uses}};--r-calls:{{r-calls}};
  --rule:{{rule}};--r-inherits:{{r-inherits}};--r-has:{{r-has}};--r-refers:{{r-refers}};--v-pub:{{v-pub}};--v-prot:{{v-prot}};--v-priv:{{v-priv}};--s-ty:{{s-ty}};--s-pn:{{s-pn}};
  --you:{{you}};--shadow:{{shadow}};--shadow-pop:{{shadow-pop}};--shadow-soft:{{shadow-soft}};
  --mono:"JetBrains Mono",ui-monospace,"SFMono-Regular",Menlo,Consolas,monospace;
  --sans:"Figtree",system-ui,-apple-system,"Segoe UI",sans-serif;
}
@media (prefers-color-scheme:dark){:root:where(:not([data-theme="light"])){
  --bg:{{bg:dark}};--panel:{{panel:dark}};--fg:{{fg:dark}};--muted:{{muted:dark}};--line:{{line:dark}};--soft:{{soft:dark}};
  --accent:{{accent:dark}};--accent-soft:{{accent-soft:dark}};--req:{{req:dark}};--req-soft:{{req-soft:dark}};
  --priv:{{priv:dark}};--pkg:{{pkg:dark}};--mod:{{mod:dark}};--ifc:{{ifc:dark}};
  --k-class:{{k-class:dark}};--k-function:{{k-function:dark}};--k-dataclass:{{k-dataclass:dark}};--k-enum:{{k-enum:dark}};--k-interface:{{k-interface:dark}};--k-abstract:{{k-abstract:dark}};--ok:{{ok:dark}};--warn:{{warn:dark}};--bad:{{bad:dark}};
  --r-owns:{{r-owns:dark}};--r-agg:{{r-agg:dark}};--r-uses:{{r-uses:dark}};--r-calls:{{r-calls:dark}};
  --rule:{{rule:dark}};--r-inherits:{{r-inherits:dark}};--r-has:{{r-has:dark}};--r-refers:{{r-refers:dark}};--v-pub:{{v-pub:dark}};--v-prot:{{v-prot:dark}};--v-priv:{{v-priv:dark}};--s-ty:{{s-ty:dark}};--s-pn:{{s-pn:dark}};
  --you:{{you:dark}};}}
:root:where([data-theme="dark"]){
  --bg:{{bg:dark}};--panel:{{panel:dark}};--fg:{{fg:dark}};--muted:{{muted:dark}};--line:{{line:dark}};--soft:{{soft:dark}};
  --accent:{{accent:dark}};--accent-soft:{{accent-soft:dark}};--req:{{req:dark}};--req-soft:{{req-soft:dark}};
  --priv:{{priv:dark}};--pkg:{{pkg:dark}};--mod:{{mod:dark}};--ifc:{{ifc:dark}};
  --k-class:{{k-class:dark}};--k-function:{{k-function:dark}};--k-dataclass:{{k-dataclass:dark}};--k-enum:{{k-enum:dark}};--k-interface:{{k-interface:dark}};--k-abstract:{{k-abstract:dark}};--ok:{{ok:dark}};--warn:{{warn:dark}};--bad:{{bad:dark}};
  --r-owns:{{r-owns:dark}};--r-agg:{{r-agg:dark}};--r-uses:{{r-uses:dark}};--r-calls:{{r-calls:dark}};
  --rule:{{rule:dark}};--r-inherits:{{r-inherits:dark}};--r-has:{{r-has:dark}};--r-refers:{{r-refers:dark}};--v-pub:{{v-pub:dark}};--v-prot:{{v-prot:dark}};--v-priv:{{v-priv:dark}};--s-ty:{{s-ty:dark}};--s-pn:{{s-pn:dark}};
  --you:{{you:dark}};}
)CSS";

// viewer/themes/night.css: where each value of the page goes; the values are the theme's.
const char* const kViewerNight = R"CSS(:root {
  --bg: {{bg}};          /* the canvas */
  --panel: {{panel}};       /* boxes, cards, buttons */
  --fg: {{fg}};          /* text and outlines */
  --muted: {{muted}};       /* secondary text */
  --line: {{line}};        /* thin rules */
  --soft: {{soft}};        /* hover */
  --accent: {{accent}};      /* selection, interfaces, the viewport in the minimap */
  --accent-soft: {{accent-soft}};
  --req: {{req}};         /* requirement chips */
  --req-soft: {{req-soft}};
  --priv: {{priv}};        /* private members */
  --pkg: {{pkg}};         /* a package */
  --mod: {{mod}};         /* a module */
  --ifc: {{ifc}};         /* an interface */
  --k-class: {{k-class}};     /* the stripe of each kind */
  --k-function: {{k-function}};
  --k-dataclass: {{k-dataclass}};
  --k-enum: {{k-enum}};
  --k-interface: {{k-interface}};
  --k-abstract: {{k-abstract}};
  --r-owns: {{r-owns}};      /* what a touched box composes, aggregates, calls and uses */
  --r-agg: {{r-agg}};
  --r-uses: {{r-uses}};
  --r-calls: {{r-calls}};
  --ok: {{ok}};          /* linked to a requirement */
  --warn: {{warn}};        /* linked to none */
  --bad: {{bad}};         /* what breaks a rule, in the logic perspective */
  --rule: {{rule}};        /* a box's outline and the relations (DS-495) */
  --r-inherits: {{r-inherits}};  /* a drawing's relation, lit: what derives (DS-493) */
  --r-has: {{r-has}};       /* a drawing's relation, lit: what holds */
  --r-refers: {{r-refers}};    /* a drawing's relation, lit: what refers */
  --v-pub: {{v-pub}};       /* a public member's dot */
  --v-prot: {{v-prot}};      /* a protected member's dot */
  --v-priv: {{v-priv}};      /* a private member's dot */
  --s-ty: {{s-ty}};        /* a member's type */
  --s-pn: {{s-pn}};        /* a parameter's name */
  --you: {{you}};         /* what the reader wrote, in a note */
  --shadow: {{shadow}};       /* under a card */
  --shadow-pop: {{shadow-pop}};    /* under a popup */
  --shadow-soft: {{shadow-soft}};  /* under a caption */
  --mono: ui-monospace, "JetBrains Mono", Menlo, Consolas, monospace;
  --sans: "Inter", system-ui, -apple-system, "Segoe UI", sans-serif;
}
)CSS";

// python/driftspec/live_page.py: where each value of the page goes; the values are the theme's.
const char* const kLivePage =
    R"CSS(:root{--bg:{{bg}};--panel:{{panel}};--fg:{{fg}};--muted:{{muted}};--line:{{line}};--accent:{{accent}};--ok:{{ok}};--err:{{err}};--warn:{{warn}};--info:{{info}};--sel:{{sel}};--on-sel:{{on-sel}};
 font-family:system-ui,"Segoe UI",sans-serif;font-size:13px;color-scheme:light}
@media (prefers-color-scheme:dark){:root:not([data-theme="light"]){--bg:{{bg:dark}};--panel:{{panel:dark}};--fg:{{fg:dark}};--muted:{{muted:dark}};--line:{{line:dark}};--accent:{{accent:dark}};--ok:{{ok:dark}};--err:{{err:dark}};--warn:{{warn:dark}};--info:{{info:dark}};--sel:{{sel:dark}};color-scheme:dark}}
:root[data-theme="dark"]{--bg:{{bg:dark}};--panel:{{panel:dark}};--fg:{{fg:dark}};--muted:{{muted:dark}};--line:{{line:dark}};--accent:{{accent:dark}};--ok:{{ok:dark}};--err:{{err:dark}};--warn:{{warn:dark}};--info:{{info:dark}};--sel:{{sel:dark}};color-scheme:dark}
)CSS";

// playground/web/index.html: where each value of the page goes; the values are the theme's.
const char* const kPlayground = R"CSS(:root {
  --page: {{page:dark}}; --bg: {{bg:dark}}; --panel: {{panel:dark}}; --raised: {{raised:dark}}; --line: {{line:dark}};
  --rule: {{rule:dark}}; --fg: {{fg:dark}}; --muted: {{muted:dark}}; --faint: {{faint:dark}}; --soft: {{soft:dark}};
  --accent: {{accent:dark}};
  --c-req: {{c-req:dark}}; --c-cst: {{c-cst:dark}}; --c-rule: {{c-rule:dark}}; --c-seq: {{c-seq:dark}}; --c-state: {{c-state:dark}}; --c-fail: {{c-fail:dark}};
  --k-class: {{k-class:dark}}; --k-interface: {{k-interface:dark}}; --k-dataclass: {{k-dataclass:dark}}; --k-enum: {{k-enum:dark}}; --k-function: {{k-function:dark}}; --k-abstract: {{k-abstract:dark}};
  --s-fn: {{s-fn:dark}}; --s-pn: {{s-pn:dark}}; --s-ty: {{s-ty:dark}}; --s-kw: {{s-kw:dark}}; --s-str: {{s-str:dark}};
  --v-pub: {{v-pub:dark}}; --v-prot: {{v-prot:dark}}; --v-priv: {{v-priv:dark}};
  --r-inherits: {{r-inherits:dark}}; --r-has: {{r-has:dark}}; --r-refers: {{r-refers:dark}}; --r-uses: {{r-uses:dark}};
  --err: var(--c-fail); --warn: var(--c-rule); --info: var(--c-seq);
  --kw: var(--s-kw); --ty: var(--s-ty); --id: var(--c-req); --com: var(--faint); --str: var(--s-str);
  --mono: ui-monospace, "JetBrains Mono", "Cascadia Code", Menlo, Consolas, monospace;
  --sans: system-ui, -apple-system, "Segoe UI", sans-serif;
  --brand: {{brand:dark}}; --on-brand: {{on-brand:dark}}; --figtree: "Figtree", system-ui, -apple-system, "Segoe UI", sans-serif;
  --coach: {{coach:dark}}; --on-coach: {{on-coach:dark}}; --shadow-card: {{shadow-card:dark}}; --shadow-float: {{shadow-float:dark}}; --eye: {{eye:dark}}; --pupil: {{pupil:dark}};
  color-scheme: dark;
}
:root[data-theme="light"] {
  --page: {{page}}; --bg: {{bg}}; --panel: {{panel}}; --raised: {{raised}}; --line: {{line}};
  --rule: {{rule}}; --fg: {{fg}}; --muted: {{muted}}; --faint: {{faint}}; --soft: {{soft}};
  --accent: {{accent}};
  --c-req: {{c-req}}; --c-cst: {{c-cst}}; --c-rule: {{c-rule}}; --c-seq: {{c-seq}}; --c-state: {{c-state}}; --c-fail: {{c-fail}};
  --k-class: {{k-class}}; --k-interface: {{k-interface}}; --k-dataclass: {{k-dataclass}}; --k-enum: {{k-enum}}; --k-function: {{k-function}}; --k-abstract: {{k-abstract}};
  --s-fn: {{s-fn}}; --s-pn: {{s-pn}}; --s-ty: {{s-ty}}; --s-kw: {{s-kw}}; --s-str: {{s-str}};
  --v-pub: {{v-pub}}; --v-prot: {{v-prot}}; --v-priv: {{v-priv}};
  --r-inherits: {{r-inherits}}; --r-has: {{r-has}}; --r-refers: {{r-refers}}; --r-uses: {{r-uses}};
  --brand: {{brand}}; --on-brand: {{on-brand}};
  --coach: {{coach}}; --on-coach: {{on-coach}}; --shadow-card: {{shadow-card}};
  color-scheme: light;
}
)CSS";

// tools/design_page.py: where each value of the page goes; the values are the theme's.
const char* const kDesignPage = R"CSS(:root {
  --bg: {{bg}}; --panel: {{panel}}; --ink: {{ink}}; --muted: {{muted}}; --rule: {{rule}};
  --accent: {{accent}}; --accent-soft: {{accent-soft}}; --mark: {{mark}}; --warn: {{warn}};
  --kw: {{kw}}; --ty: {{ty}}; --id: {{id}}; --cm: {{cm}}; --st: {{st}}; --ar: {{ar}};
  --sans: "IBM Plex Sans", "Segoe UI", system-ui, sans-serif;
  --mono: "JetBrains Mono", "Cascadia Code", ui-monospace, Menlo, Consolas, monospace;
}
@media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) {
  --bg: {{bg:dark}}; --panel: {{panel:dark}}; --ink: {{ink:dark}}; --muted: {{muted:dark}}; --rule: {{rule:dark}};
  --accent: {{accent:dark}}; --accent-soft: {{accent-soft:dark}}; --mark: {{mark:dark}}; --warn: {{warn:dark}};
  --kw: {{kw:dark}}; --ty: {{ty:dark}}; --id: {{id:dark}}; --cm: {{cm:dark}}; --st: {{st:dark}}; --ar: {{ar:dark}}; color-scheme: dark } }
:root[data-theme="dark"] {
  --bg: {{bg:dark}}; --panel: {{panel:dark}}; --ink: {{ink:dark}}; --muted: {{muted:dark}}; --rule: {{rule:dark}};
  --accent: {{accent:dark}}; --accent-soft: {{accent-soft:dark}}; --mark: {{mark:dark}}; --warn: {{warn:dark}};
  --kw: {{kw:dark}}; --ty: {{ty:dark}}; --id: {{id:dark}}; --cm: {{cm:dark}}; --st: {{st:dark}}; --ar: {{ar:dark}}; color-scheme: dark }
)CSS";

}  // namespace

// DriftSpec's look has one source (CST-00012-1): its values and where each goes, here since driftspec draws with
// driftcore's theme (DS-647, M5), handed to driftcore as they are.
drift::core::theme::Palette DrawingPalette::made() {
  std::vector<Token> tokens = drawingTokens();
  std::map<std::string, std::vector<Token>> pages = pageTokens();
  drawnAsThePlayground(tokens, pages);
  viewedAsThePlayground(pages);
  return drift::core::theme::Palette(std::move(tokens), std::move(pages), kDrawing,
                                     // each kind's badge in a terminal (DS-441); a box that names no classifier is a class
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
                                     {{"viewer", kViewer},
                                      {"viewer-night", kViewerNight},
                                      {"live", kLivePage},
                                      {"playground", kPlayground},
                                      {"design-page", kDesignPage}});
}

DrawingPalette::DrawingPalette() : palette_(made()) {}

}  // namespace theme
}  // namespace ds
}  // namespace drift
