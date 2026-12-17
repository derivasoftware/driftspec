#include "drift/ds/render/DeploymentView.hpp"

#include <map>

#include "drift/core/text/Text.hpp"
#include "drift/ds/axis/Cut.hpp"
#include "drift/ds/query/ClassBoxes.hpp"

namespace drift {
namespace ds {
namespace render {

using drift::core::text::splitTrimmed;

std::vector<std::string> DeploymentView::deploymentsOf(const model::Entity& diagram) const {
  std::vector<std::string> out;
  for (std::string written : splitTrimmed(diagram.field("include"), ',')) {
    if (written.size() > 3 && written.compare(written.size() - 3, 3, "::*") == 0) written.resize(written.size() - 3);
    const model::Entity* e = model_.find(written);
    if (!e || e->expected || e->kind != model::Kind::Deployment) continue;  // a deployment diagram draws deployments
    out.push_back(e->id);
  }
  return out;
}

drift::core::render::IrDocument DeploymentView::project(const model::Entity& diagram) const {
  const std::vector<std::string> deployments = deploymentsOf(diagram);
  if (deployments.empty()) {
    drift::core::render::IrDocument out;
    out.notice = "No deployment selected: include names a deployment (core@libcore)";
    return out;
  }
  return project(deployments);
}

drift::core::render::IrDocument DeploymentView::project(const std::vector<std::string>& deployments) const {
  copies_.clear();
  topOf_.clear();
  drift::core::render::IrDocument out;
  for (const std::string& d : deployments) {
    std::set<std::string> visiting;
    place(d, d, "", d, visiting, out);
  }
  // the modules' relations, lifted onto the modules drawn, each kind kept and drawn once (§2.1)
  std::set<std::string> drawn;
  model_.index().visitAll([&](const model::Relation& r) {
    if (!query::ClassBoxes::drawnAsEdge(r.kind)) return;
    const std::string a = moduleOf(r.from), b = moduleOf(r.to);
    if (a.empty() || b.empty() || a == b) return;
    const std::string kind = query::ClassBoxes::edgeKind(r.kind);  // each relation's kind kept: never one "depends"
    if (kind.empty()) return;
    const auto [from, to] = ends(a, b);
    if (from.empty() || !drawn.insert(from + "|" + to + "|" + kind).second) return;
    drift::core::render::IrEdge e = drift::core::render::IrEdge::between(from, to, kind);
    e.refs["bond"] = axis::Cut::bondOf(r.kind);
    out.edges.push_back(e);
  });
  return out;
}

void DeploymentView::place(const std::string& deployment, const std::string& node, const std::string& parent, const std::string& top,
                           std::set<std::string>& visiting, drift::core::render::IrDocument& out) const {
  const model::Entity* d = model_.find(deployment);
  if (!d || !visiting.insert(deployment).second) return;  // a deployment that holds itself is drawn once
  drift::core::render::IrNode container;
  container.id = node;
  container.kind = "container";
  container.classifier = "package";
  const std::string kind = d->field("kind");
  container.label = kind.empty() ? d->name : d->name + " \xC2\xAB" + kind + "\xC2\xBB";
  container.parent = parent;
  if (node != deployment) {  // a copy outside its home: dashed, its home's path on hover (Q7)
    container.refs["home"] = deployment;
    container.title = deployment;
  }
  out.nodes.push_back(container);
  // the names it holds more than once: libdriftspec holds ds::render and core::render, two boxes of one name
  std::map<std::string, int> named;
  for (const model::Relation& r : model_.index().relationsFromOfKind(deployment, "contains"))
    if (const model::Entity* held = model_.find(r.to)) ++named[held->name];
  for (const model::Relation& r : model_.index().relationsFromOfKind(deployment, "contains")) {
    const model::Entity* held = model_.find(r.to);
    if (!held) continue;
    // its own identity where it is drawn in its home; elsewhere the node it is drawn in and its name, or its identity
    // when the node holds another of that name: two copies never share an id
    const std::string id = !r.capture && node == deployment ? held->id : node + "::" + (named[held->name] > 1 ? held->id : held->name);
    if (held->kind == model::Kind::Deployment) {
      place(held->id, id, node, top, visiting, out);
      continue;
    }
    if (held->kind != model::Kind::Module) continue;
    drift::core::render::IrNode box;
    box.id = id;
    box.kind = "box";
    box.classifier = "namespace";
    box.label = held->name;
    box.parent = node;
    if (id != held->id) {
      box.refs["home"] = held->id;
      box.title = held->id;
    }
    out.nodes.push_back(box);
    copies_[held->id].push_back(id);
    topOf_[id] = top;
  }
  visiting.erase(deployment);
}

std::string DeploymentView::moduleOf(const std::string& id) const {
  const model::Index index = model_.index();
  for (std::string s = id; !s.empty(); s = index.parent(s))
    if (copies_.count(s)) return s;
  return "";
}

std::pair<std::string, std::string> DeploymentView::ends(const std::string& a, const std::string& b) const {
  // the copies of the two ends that one deployment drawn holds together; when none does, every pair of them
  std::vector<std::pair<std::string, std::string>> pairs, together;
  for (const std::string& ca : copies_[a])
    for (const std::string& cb : copies_[b]) {
      pairs.emplace_back(ca, cb);
      if (topOf_[ca] == topOf_[cb]) together.push_back({ca, cb});
    }
  if (!together.empty()) pairs = together;
  // several: the relation comes out of the box's home, and reaches the other end's home (§2.1)
  const auto keep = [&](bool first, const std::string& home) {
    if (pairs.size() < 2) return;
    std::vector<std::pair<std::string, std::string>> kept;
    for (const auto& p : pairs)
      if ((first ? p.first : p.second) == home) kept.push_back(p);
    if (!kept.empty()) pairs = kept;
  };
  keep(true, a);
  keep(false, b);
  // still several, none of them the home: §2.1 does not choose, and no copy is drawn as the one (DS-950 Q7, §7.7 open)
  if (pairs.size() != 1) return {"", ""};
  return pairs.front();
}

}  // namespace render
}  // namespace ds
}  // namespace drift
