#include "drift/ds/format/RequirementRows.hpp"

#include <algorithm>

#include "drift/ds/format/RequirementOrder.hpp"

namespace drift {
namespace ds {
namespace format {

std::map<std::string, std::set<std::string>> RequirementRows::shownIn(const drift::core::scene::SceneDocument& document) {
  std::map<std::string, const drift::core::scene::Node*> nodes;
  for (const auto& n : document.nodes) nodes[n.id] = &n;
  const auto box = [&nodes](std::string id) {
    for (auto at = nodes.find(id); at != nodes.end() && at->second->kind == "row"; at = nodes.find(id)) id = at->second->parent;
    return id;
  };
  std::map<std::string, std::set<std::string>> out;
  for (const auto& d : document.diagrams) {
    const std::set<std::string> drawn(d.nodes.begin(), d.nodes.end());
    for (const auto& r : document.requirements)
      for (const auto& n : r.nodes)
        if (drawn.count(n) || drawn.count(box(n))) {
          out[r.id].insert(d.name);
          break;
        }
  }
  return out;
}

std::optional<std::vector<std::string>> RequirementRows::selected(const drift::core::scene::SceneDocument& document,
                                                                  const std::string& diagram) {
  std::vector<std::string> out;
  if (diagram.empty()) {
    for (const auto& r : document.requirements) out.push_back(r.id);
    return out;
  }
  if (std::none_of(document.diagrams.begin(), document.diagrams.end(),
                   [&diagram](const drift::core::scene::DiagramView& d) { return d.name == diagram; }))
    return std::nullopt;
  for (const auto& [id, diagrams] : shownIn(document))
    if (diagrams.count(diagram)) out.push_back(id);
  return out;
}

std::vector<RequirementRow> RequirementRows::of(const drift::core::scene::SceneDocument& document, const std::vector<std::string>& ids) {
  const std::set<std::string> wanted(ids.begin(), ids.end());
  std::vector<RequirementEntry> entries;
  for (const auto& r : document.requirements) entries.push_back({r.id, r.kind, r.parent});
  std::vector<RequirementRow> out;
  for (const RequirementPlace& place : RequirementOrder::of(entries)) {  // the report's order, a child reached under its parent
    const drift::core::scene::Requirement& r = document.requirements[place.at];
    if (!wanted.count(r.id)) continue;
    RequirementRow row{r.id, r.kind, r.title, r.status, r.parent, {}, {}};
    for (const auto& n : r.nodes) row.realisedBy.push_back(n.substr(n.find_last_of('@') + 1));
    for (const auto& v : document.verifications)
      if (std::find(v.requirements.begin(), v.requirements.end(), r.id) != v.requirements.end()) row.verifiedBy.push_back(v.id);
    out.push_back(std::move(row));
  }
  return out;
}

}  // namespace format
}  // namespace ds
}  // namespace drift
