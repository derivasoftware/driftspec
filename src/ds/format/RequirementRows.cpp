#include "drift/ds/format/RequirementRows.hpp"

#include <algorithm>

namespace drift {
namespace ds {
namespace format {

std::map<std::string, std::set<std::string>> RequirementRows::shownIn(const scene::SceneDocument& document) {
  std::map<std::string, const scene::Node*> nodes;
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

std::optional<std::vector<std::string>> RequirementRows::selected(const scene::SceneDocument& document, const std::string& diagram) {
  std::vector<std::string> out;
  if (diagram.empty()) {
    for (const auto& r : document.requirements) out.push_back(r.id);
    return out;
  }
  if (std::none_of(document.diagrams.begin(), document.diagrams.end(),
                   [&diagram](const scene::DiagramView& d) { return d.name == diagram; }))
    return std::nullopt;
  for (const auto& [id, diagrams] : shownIn(document))
    if (diagrams.count(diagram)) out.push_back(id);
  return out;
}

void RequirementRows::walk(const scene::SceneDocument& document, const scene::Requirement& r, const std::set<std::string>& ids,
                           std::set<std::string>& out_walked, std::vector<RequirementRow>& out_rows) {
  if (!out_walked.insert(r.id).second) return;  // a cycle of refines a design may write: each is listed once
  if (ids.count(r.id)) {
    RequirementRow row{r.id, r.kind, r.title, r.status, r.parent, {}, {}};
    for (const auto& n : r.nodes) row.realisedBy.push_back(n.substr(n.find_last_of('@') + 1));
    for (const auto& v : document.verifications)
      if (std::find(v.requirements.begin(), v.requirements.end(), r.id) != v.requirements.end()) row.verifiedBy.push_back(v.id);
    out_rows.push_back(std::move(row));
  }
  for (const auto& c : document.requirements)  // what refines it, whether it is selected or not
    if (c.parent == r.id) walk(document, c, ids, out_walked, out_rows);
}

std::vector<RequirementRow> RequirementRows::of(const scene::SceneDocument& document, const std::vector<std::string>& ids) {
  const std::set<std::string> wanted(ids.begin(), ids.end());
  std::set<std::string> known;
  for (const auto& r : document.requirements) known.insert(r.id);
  // the report's order: use cases, requirements, constraints, then a kind the three do not name, each at the top of its
  // tree; a requirement whose parent the scene does not carry stands at the top of its own, so each is listed once
  const auto top = [&known](const scene::Requirement& r) { return r.parent.empty() || !known.count(r.parent); };
  std::vector<RequirementRow> out;
  std::set<std::string> walked;
  for (const char* kind : {"usecase", "requirement", "constraint"})
    for (const auto& r : document.requirements)
      if (r.kind == kind && top(r)) walk(document, r, wanted, walked, out);
  for (const auto& r : document.requirements)
    if (r.kind != "usecase" && r.kind != "requirement" && r.kind != "constraint" && top(r)) walk(document, r, wanted, walked, out);
  return out;
}

}  // namespace format
}  // namespace ds
}  // namespace drift
