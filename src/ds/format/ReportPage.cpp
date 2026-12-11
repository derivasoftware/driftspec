#include "drift/ds/format/ReportPage.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/format/RequirementOrder.hpp"
#include "drift/ds/format/RequirementRows.hpp"

namespace drift {
namespace ds {
namespace format {

// the page's own layout, over the viewer's colours and fonts (var(--bg), var(--fg), ...): the look is the viewer's
const std::string& ReportPage::layout() {
  static const std::string css = R"CSS(
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.55 var(--sans)}
header,main{max-width:1060px;margin:0 auto;padding:0 28px}
header{padding-top:36px;padding-bottom:12px;border-bottom:1px solid var(--line)}
h1{font-size:26px;margin:0 0 6px}
h2{font-size:20px;margin:40px 0 14px;padding-bottom:6px;border-bottom:1px solid var(--line)}
h3{font-size:15px;margin:0 0 4px;display:flex;gap:10px;align-items:baseline;flex-wrap:wrap}
nav a,.meta{color:var(--muted)}
nav a{margin-right:18px}
a{color:var(--accent);text-decoration:none}
a:hover{text-decoration:underline}
.id{font:600 12px var(--mono);color:var(--req)}
.st{font:500 11px var(--mono);padding:1px 7px;border-radius:9px;border:1px solid var(--line);color:var(--muted)}
.st-approved{color:var(--ok);border-color:var(--ok)}
.st-draft{color:var(--warn);border-color:var(--warn)}
.st-obsolete{color:var(--muted);text-decoration:line-through}
article{background:var(--panel);border:1px solid var(--line);border-radius:8px;padding:12px 16px;margin:10px 0}
article article{background:var(--bg)}
.children{margin-left:18px}
.text{margin:6px 0;white-space:pre-line}
dl{display:grid;grid-template-columns:110px 1fr;gap:2px 12px;margin:8px 0 0;font-size:13px}
dt{color:var(--muted)}
dd{margin:0}
code{font:12px var(--mono)}
.tests{margin:2px 0 0;padding-left:18px;font:12px var(--mono);color:var(--muted);overflow-wrap:anywhere}
dd,code{overflow-wrap:anywhere}
figure{margin:18px 0;background:var(--panel);border:1px solid var(--line);border-radius:8px;padding:12px 16px;overflow-x:auto}
figcaption{display:flex;gap:10px;align-items:baseline;margin-bottom:10px}
figcaption b{font:600 14px var(--mono)}
.kind{color:var(--muted);font-size:12px}
.shows{font-size:13px;color:var(--muted);margin:8px 0 0}
figure svg{max-width:100%;height:auto}
@media print{body{background:none}article,figure{break-inside:avoid}nav{display:none}}
)CSS";
  return css;
}

std::string ReportPage::name() const { return "report"; }

std::string ReportPage::escape(const std::string& text) {
  std::string out;
  for (const char c : text) out += c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '&' ? "&amp;" : c == '"' ? "&quot;" : std::string(1, c);
  return out;
}

// letters, digits, - and _ as they are, any other byte as . and its two hex digits: two identities never share an anchor
std::string ReportPage::anchor(const std::string& prefix, const std::string& id) {
  static const char* const hex = "0123456789abcdef";
  std::string out = prefix;
  for (const char c : id) {
    const auto b = static_cast<unsigned char>(c);
    if (std::isalnum(b) || c == '-' || c == '_') {
      out += c;
    } else {
      out += '.';
      out += hex[b >> 4];
      out += hex[b & 15];
    }
  }
  return out;
}

// a stylesheet inside an HTML page holds for the whole page: each drawing carries render's, and the page keeps each
// distinct one once, where it is first met
std::string ReportPage::unrepeated(const std::string& drawing, std::set<std::string>& seen) {
  std::string out = drawing;
  for (size_t at = out.find("<style"); at != std::string::npos;) {
    const size_t end = out.find("</style>", at);
    if (end == std::string::npos) break;
    const size_t past = end + 8;
    if (!seen.insert(out.substr(at, past - at)).second) {
      out.erase(at, past - at);
      at = out.find("<style", at);
    } else {
      at = out.find("<style", past);
    }
  }
  return out;
}

// a requirement is shown where a diagram shows a node answering to it: a member row counts for the box that holds it
std::string ReportPage::requirement(const drift::core::scene::SceneDocument& document, const drift::core::scene::Requirement& r,
                                    const std::map<std::string, std::set<std::string>>& shown) {
  std::string h = "<article id=\"" + anchor("r-", r.id) + "\"><h3><span class=\"id\">" + escape(r.id) + "</span>";
  if (!r.status.empty()) h += "<span class=\"st st-" + escape(r.status) + "\">" + escape(r.status) + "</span>";
  h += "<span>" + escape(r.title) + "</span></h3>";
  if (!r.signature.empty()) h += "<p><code>" + escape(r.signature) + "</code></p>";
  if (!r.text.empty()) h += "<p class=\"text\">" + escape(r.text) + "</p>";
  std::string facts;
  if (!r.outcomes.empty()) {
    std::string list;
    for (const auto& o : r.outcomes) list += (list.empty() ? "" : " · ") + escape(o.name);
    facts += "<dt>Outcomes</dt><dd>" + list + "</dd>";
  }
  if (!r.binds.empty()) {
    std::string list;
    for (const auto& b : r.binds) list += (list.empty() ? "" : ", ") + ("<a href=\"#" + anchor("r-", b) + "\">" + escape(b) + "</a>");
    facts += "<dt>Bound by</dt><dd>" + list + "</dd>";
  }
  if (!r.nodes.empty()) {
    std::string list;
    for (const auto& n : r.nodes) list += (list.empty() ? "" : ", ") + ("<code>" + escape(n.substr(n.find_last_of('@') + 1)) + "</code>");
    facts += "<dt>Realised by</dt><dd>" + list + "</dd>";
  }
  std::string verified;
  for (const auto& v : document.verifications) {
    if (std::find(v.requirements.begin(), v.requirements.end(), r.id) == v.requirements.end()) continue;
    verified += "<div><span class=\"id\">" + escape(v.id) + "</span> " + escape(v.method) +
                (v.status.empty() ? "" : " · " + escape(v.status)) + " · " + escape(v.title);
    if (!v.tests.empty()) {
      verified += "<ul class=\"tests\">";
      for (const auto& t : v.tests) verified += "<li>" + escape(t) + "</li>";
      verified += "</ul>";
    }
    verified += "</div>";
  }
  if (!verified.empty()) facts += "<dt>Verified by</dt><dd>" + verified + "</dd>";
  if (const auto s = shown.find(r.id); s != shown.end()) {
    std::string list;
    for (const auto& d : s->second) list += (list.empty() ? "" : ", ") + ("<a href=\"#" + anchor("d-", d) + "\">" + escape(d) + "</a>");
    facts += "<dt>Shown in</dt><dd>" + list + "</dd>";
  }
  if (!facts.empty()) h += "<dl>" + facts + "</dl>";
  return h;
}

std::string ReportPage::requirements(const drift::core::scene::SceneDocument& document,
                                     const std::map<std::string, std::set<std::string>>& shown) {
  std::vector<RequirementEntry> entries;
  for (const auto& r : document.requirements) entries.push_back({r.id, r.kind, r.parent});
  std::string h;
  std::vector<bool> open;  // the articles not yet closed, outermost first: whether each has opened its children
  const auto close = [&h, &open](std::size_t depth) {
    for (; open.size() > depth; open.pop_back()) h += open.back() ? "</div></article>" : "</article>";
  };
  for (const RequirementPlace& place : RequirementOrder::of(entries)) {
    close(static_cast<std::size_t>(place.depth));
    if (!open.empty() && !open.back()) {
      h += "<div class=\"children\">";
      open.back() = true;
    }
    h += requirement(document, document.requirements[place.at], shown);
    open.push_back(false);
  }
  close(0);
  return h;
}

std::string ReportPage::figure(const drift::core::scene::DiagramView& d, const std::string& drawing, const std::set<std::string>& shows) {
  std::string h = "<figure id=\"" + anchor("d-", d.name) + "\"><figcaption><b>" + escape(d.name) + "</b><span class=\"kind\">" +
                  escape(d.kind) + "</span></figcaption>" + drawing;
  if (!shows.empty()) {
    std::string list;
    for (const auto& r : shows) list += (list.empty() ? "" : ", ") + ("<a href=\"#" + anchor("r-", r) + "\">" + escape(r) + "</a>");
    h += "<p class=\"shows\">Shows " + list + "</p>";
  }
  return h + "</figure>";
}

std::string ReportPage::write(const drift::core::scene::SceneDocument& document, const drift::core::format::FormatOptions& options,
                              drift::core::emit::ISink&) const {
  const std::string title = options.title.empty() ? "Report" : options.title;
  const auto shown = RequirementRows::shownIn(document);  // the one rule a selection is read by (DS-195)
  std::map<std::string, std::set<std::string>> shows;     // by diagram, the requirements it shows
  for (const auto& [r, diagrams] : shown)
    for (const auto& d : diagrams) shows[d].insert(r);

  std::map<std::string, int> byStatus;
  for (const auto& r : document.requirements) ++byStatus[r.status.empty() ? "unstated" : r.status];
  std::string counts = std::to_string(document.requirements.size()) + " requirements, constraints and use cases";
  for (const auto& [status, n] : byStatus) counts += " · " + std::to_string(n) + " " + status;
  counts +=
      " · " + std::to_string(document.verifications.size()) + " verifications · " + std::to_string(options.drawings.size()) + " diagrams";

  std::string style = options.css;  // the viewer's look first, then whatever the reader adds
  for (size_t at = style.find("</"); at != std::string::npos; at = style.find("</", at + 3)) style.replace(at, 2, "<\\/");
  std::string h =
      "<!doctype html>\n<html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" "
      "content=\"width=device-width,initial-scale=1\"><title>" +
      escape(title) + "</title><style>" + layout() + "</style><style>" + style + "</style></head><body>";
  h += "<header><h1>" + escape(title) + "</h1><p class=\"meta\">" + counts +
       "</p><nav><a href=\"#requirements\">Requirements</a><a href=\"#diagrams\">Diagrams</a></nav></header><main>";

  // use cases first, then the requirements and constraints, each with what refines it inside (RequirementOrder)
  h += "<section id=\"requirements\"><h2>Requirements</h2>" + requirements(document, shown);
  // every diagram render draws, by name; its kind and what it shows as the scene gives them, when it gives them
  std::map<std::string, const drift::core::scene::DiagramView*> views;
  for (const auto& d : document.diagrams) views[d.name] = &d;
  h += "</section><section id=\"diagrams\"><h2>Diagrams</h2>";
  std::set<std::string> styles;  // the drawings' stylesheets met so far
  for (const auto& [name, drawing] : options.drawings) {
    const auto v = views.find(name);
    const drift::core::scene::DiagramView d = v != views.end() ? *v->second : drift::core::scene::DiagramView{name, "", {}};
    const auto s = shows.find(name);
    h += figure(d, unrepeated(drawing, styles), s == shows.end() ? std::set<std::string>{} : s->second);
  }
  return h + "</section></main></body></html>\n";
}

}  // namespace format
}  // namespace ds
}  // namespace drift
