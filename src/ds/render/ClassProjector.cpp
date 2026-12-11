#include "drift/ds/render/ClassProjector.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/text/Text.hpp"
#include "drift/ds/model/ModuleVariables.hpp"
#include "drift/ds/query/ClassBoxes.hpp"
#include "drift/ds/query/Filter.hpp"
#include "drift/ds/render/DeploymentView.hpp"

namespace drift {
namespace ds {
namespace render {

using drift::core::text::splitTrimmed;

drift::core::render::IrDocument ClassProjector::project(const model::Entity& entity) const {
  const model::Entity* diagram = &entity;
  // a diagram that includes deployments alone draws them and what they hold (DS-950)
  const DeploymentView deployments(model_);
  if (const std::vector<std::string> named = deployments.deploymentsOf(entity); !named.empty()) return deployments.project(named);
  // `show` adds optional detail (ownership, multiplicity, operators, notes, derived-stereotypes);
  // `hide` removes compartments (fields, methods). Nothing written = members only.
  const std::vector<std::string> showList = splitTrimmed(diagram->field("show"), ',');
  const std::set<std::string> show(showList.begin(), showList.end());
  const std::vector<std::string> hideList = splitTrimmed(diagram->field("hide"), ',');
  const std::set<std::string> hide(hideList.begin(), hideList.end());
  auto shows = [&](const char* what) { return show.count(what) > 0; };
  auto hidden = [&](const char* what) { return hide.count(what) > 0; };

  // what the diagram takes is the query's filter of it (DS-127); the boxes around are drawn here
  const auto filter = query::FilterFactory::of(metamodel_, *diagram);
  const std::set<std::string> selected = filter->boxes(model_);  // through IFilter, never a concrete filter (DS-423)
  const std::set<std::string> containers = query::ClassBoxes::containers(model_, selected);
  auto up = [](const std::string& s) { return model::Scope(model::Scope(s).outer().text()).box().text(); };

  drift::core::render::IrDocument out;
  std::set<std::string> placed;

  const model::Index tree = model_.index();
  auto parentOf = [&](const model::Entity& e) -> std::string {
    std::string s = model::Scope(e.scope).box().text();  // a package scope (app@core@) names the package app@core
    // up the model's tree where it holds the box; by the text where it holds none, as for an interface written in a
    // package, which the tree leaves without a holder (DS-506)
    while (!s.empty()) {
      if (containers.count(s)) return s;
      const std::string held = tree.parent(s);
      s = held.empty() ? up(s) : held;
    }
    return "";
  };

  for (const auto& id : containers) {
    const model::Entity& m = *model_.find(id);
    const std::string label = id.substr(id.find_last_of('@') == std::string::npos ? 0 : id.find_last_of('@') + 1);  // without its packages
    drift::core::render::IrNode node;
    node.id = id;
    node.kind = "container";
    node.label = label;
    node.classifier = m.kind == model::Kind::Package ? "package" : "namespace";
    node.parent = parentOf(m);
    out.nodes.push_back(node);
    placed.insert(id);
    // a module's variables are its attributes: one box in it, named after it, listing them as a class does (DS-26)
    if (m.kind != model::Kind::Module || hidden("fields")) continue;
    std::vector<const model::Entity*> members;
    for (const auto& member : model_.index().members(id)) members.push_back(model_.find(member));
    const std::vector<const model::Entity*> variables = model::ModuleVariables::of(members);  // as written (DS-983)
    if (variables.empty()) continue;
    drift::core::render::IrNode box;
    box.id = id + "#variables";
    box.kind = "box";
    box.label = m.name;
    box.classifier = "class";
    box.stereotype = "variables";
    box.parent = id;
    std::vector<std::string> lines;
    for (const model::Entity* v : variables) lines.push_back(memberLine(*v));
    box.sections = {lines};
    box.sectionKinds = {"attributes"};
    out.nodes.push_back(box);
    placed.insert(box.id);
  }

  // with `show: rules`, the rules that speak of each box drawn and the ones it breaks (DS-1023): an entity a rule's
  // ranges cover, or the first binding of a breach, counts for the nearest box drawn that holds it, as the map lands it
  std::map<std::string, std::set<std::string>> speaking, breaking;
  if (shows("rules")) {
    auto boxOf = [&](std::string s) {
      while (!s.empty() && !selected.count(s)) {
        const std::string held = tree.parent(s);
        const std::string next = held.empty() ? up(s) : held;
        if (next == s) return std::string();
        s = next;
      }
      return s;
    };
    for (const auto& [rule, entities] : model_.speaks())
      for (const auto& entity : entities)
        if (const std::string box = boxOf(entity); !box.empty()) speaking[box].insert(rule);
    for (const auto& [rule, list] : model_.breaches())
      for (const auto& b : list)
        if (!b.bindings.empty())
          if (const std::string box = boxOf(b.bindings.front().second); !box.empty()) {
            breaking[box].insert(rule);
            speaking[box].insert(rule);
          }
  }

  for (const auto& id : selected) {
    const model::Entity& e = *model_.find(id);
    if (!isBox(e)) continue;
    drift::core::render::IrNode node;
    node.id = id;
    node.kind = "box";
    node.label = displayName(e);
    node.parent = parentOf(e);
    const std::string stereotypes = e.field("stereotypes");
    if (e.kind == model::Kind::Function) {
      node.classifier = "function";
      node.stereotype = "function";
      if (!hidden("methods")) {
        node.sections = {{memberLine(e)}};
        node.sectionKinds = {"methods"};
      }
    } else if (e.kind == model::Kind::Enum) {
      node.classifier = "enum";
      node.stereotype = "enum";
      node.sections = {splitTrimmed(e.field("values"), ',')};
      node.sectionKinds = {"attributes"};
    } else {
      const bool interface = e.kind == model::Kind::Interface;
      node.classifier = interface ? "interface" : e.has("dataclass") ? "dataclass" : "class";
      node.abstract = interface || stereotypes.find("abstract") != std::string::npos;
      // the badge: derived stereotypes, then the operator symbols the families do not already say
      std::vector<std::string> badges;
      if (shows("derived-stereotypes")) badges = splitTrimmed(stereotypes, ',');
      if (shows("operators")) {
        for (const auto& op : splitTrimmed(e.field("operators"), ',')) {
          if (op != "==" && op != "!=" && op != "ordered" && op != "hash" && op != "print") badges.push_back(op);
        }
      }
      if (!badges.empty()) {
        std::string st;
        for (const auto& b : badges) st += (st.empty() ? "" : ", ") + b;
        node.stereotype = st;
      }
      std::vector<const model::Entity*> members;
      for (const auto& member : model_.index().members(id)) members.push_back(model_.find(member));
      std::sort(members.begin(), members.end(), [](const model::Entity* a, const model::Entity* b) {
        return a->location.line < b->location.line;  // source order, not identity order
      });
      std::vector<std::string> attributes, methods;
      for (const model::Entity* m : members) {
        if (m->kind == model::Kind::Attribute) attributes.push_back(memberLine(*m));
        if (m->kind == model::Kind::Method || m->kind == model::Kind::Operation) methods.push_back(memberLine(*m));
        if (m->kind == model::Kind::Operator && shows("operators") && !m->field("params").empty()) methods.push_back(memberLine(*m));
      }
      if (!hidden("fields") && !attributes.empty()) {
        node.sections.push_back(attributes);
        node.sectionKinds.push_back("attributes");
      }
      if (!hidden("methods") && !methods.empty()) {
        node.sections.push_back(methods);
        node.sectionKinds.push_back("methods");
      }
    }
    const std::string note = e.field("note");
    out.nodes.push_back(node);
    placed.insert(id);
    if (shows("notes") && !note.empty()) {
      drift::core::render::IrNode n;
      n.id = id + "::note";
      n.kind = "note";
      n.label = note;
      out.nodes.push_back(n);
      out.edges.push_back(drift::core::render::IrEdge::between(id + "::note", id, "attachment"));
    }
    if (const auto spoken = speaking.find(id); spoken != speaking.end()) {
      // one note: by name the rules it breaks, then one line counting the others, the map's cap (DS-271)
      std::vector<std::string> broken;
      if (const auto b = breaking.find(id); b != breaking.end())
        for (const auto& rule : b->second)
          if (const model::Entity* r = model_.find(rule)) broken.push_back(r->name);
      std::sort(broken.begin(), broken.end());
      std::string text;
      for (const auto& name : broken) text += (text.empty() ? "" : "\n") + std::string("\u2717 ") + name;
      const std::size_t rest = spoken->second.size() - broken.size();
      if (rest) text += (text.empty() ? "\u00b7 " : "\n+") + std::to_string(rest) + (rest == 1 ? " rule" : " rules");
      drift::core::render::IrNode n;
      n.id = id + "::rules";
      n.kind = "note";
      n.label = text;
      n.classifier = broken.empty() ? "rule" : "breach";
      n.parent = node.parent;  // beside its box, inside what holds it
      out.nodes.push_back(n);
      out.edges.push_back(drift::core::render::IrEdge::between(id + "::rules", id, "attachment"));
    }
    if (shows("requirements")) {
      // the artefacts this entity realises or is bound by, one note
      std::vector<std::string> lines;
      for (const auto& r : model_.index().from(id)) {
        if (r.kind != "satisfies" && r.kind != "constrained-by") continue;
        const model::Entity* a = model_.find(r.to);
        if (!a || a->expected) continue;
        lines.push_back(a->id + "  " + a->field("title"));
      }
      if (!lines.empty()) {
        std::string text;
        for (const auto& l : lines) text += (text.empty() ? "" : "\n") + l;
        drift::core::render::IrNode n;
        n.id = id + "::artefacts";
        n.kind = "note";
        n.label = text;
        n.classifier = "requirement";
        out.nodes.push_back(n);
        out.edges.push_back(drift::core::render::IrEdge::between(id + "::artefacts", id, "attachment"));
      }
    }
  }

  // relations: lifted from members to their class; one edge per (from, to, kind, label). An edge reaches a box
  // drawn, so only the relations that reach one are read, in the model's order, in place (DS-929): a pass over
  // every relation of the model, copied, cost each class diagram the size of the whole design
  std::set<std::string> drawn;
  model_.index().visitReaching(placed, [&](const model::Relation& r) {
    std::string kind = edgeKind(r.kind);  // drawn as written: inheriting is inheritance (DS-301)
    if (kind.empty()) return;
    const model::Entity* from = model_.find(r.from);
    const model::Entity* to = model_.find(r.to);
    if (!from || !to) return;
    if (to->kind == model::Kind::Enum && kind == "composition") kind = "association";  // a value has no lifetime to own
    const std::string fromClass = query::ClassBoxes::drawnFrom(model_, *from);         // a behaviour's relation is its subject's (DS-219)
    if (!placed.count(fromClass)) return;
    const bool held = r.kind == "owns" || r.kind == "refs" || r.kind == "shares";
    if (fromClass == r.to && !held) return;  // of itself a class shows what it holds, not what it uses (DS-845)
    std::string label;
    if (held) {
      if (shows("ownership")) label = from->name;
      if (shows("multiplicity") && !r.multiplicity.empty()) label += (label.empty() ? "" : " ") + r.multiplicity;
    } else if (r.kind == "bounded-by") {
      label = "T: " + to->name;
    }
    const std::string key = fromClass + "|" + r.to + "|" + kind + "|" + label;
    if (!drawn.insert(key).second) return;
    drift::core::render::IrEdge edge = drift::core::render::IrEdge::between(fromClass, r.to, kind);
    edge.label = label;
    edge.refs["bond"] = axis::Cut::bondOf(r.kind);  // what it reads as between boxes, once lifted (DS-230)
    out.edges.push_back(edge);
  });
  // what a box does counts as much as what it declares, with or without open: (DS-219): its behaviours cross
  // boxes too. Types alone would leave an interface unconnected to what handles it
  // only the couplings that reach a placed box, in the model's order as before, and not every one of the model (DS-942)
  std::vector<model::Relation> couplings;
  model_.index().visitReaching(placed, [&](const model::Relation& r) {
    if (r.kind == "couples-transient" || r.kind == "couples-structural") couplings.push_back(r);
  });
  for (const auto& r : couplings) {
    const model::Entity* seq = model_.find(r.from);
    if (!seq) continue;
    const std::string owner = query::ClassBoxes::drawnFrom(model_, *seq);
    if (!placed.count(owner) || owner == r.to) continue;
    // an edge between the two already says it (an attribute's ownership, a type used): no second arrow
    const std::string pair = owner + "|" + r.to + "|";
    const auto at = drawn.lower_bound(pair);
    if (at != drawn.end() && at->compare(0, pair.size(), pair) == 0) continue;
    drawn.insert(pair + "dependency||");
    drift::core::render::IrEdge edge = drift::core::render::IrEdge::between(owner, r.to, "dependency");
    edge.refs["bond"] = axis::Cut::bondOf(r.kind);
    out.edges.push_back(edge);
  }
  // a cut written (`open:`, `close:`, `cut:`) says which boxes close: the drawing is lifted onto it (DS-229)
  const axis::Cut cut(model_, metamodel_, *diagram);
  if (cut.written()) return closeBoxes(std::move(out), cut);
  return out;
}

drift::core::render::IrDocument ClassProjector::closeBoxes(drift::core::render::IrDocument doc, const axis::Cut& cut) const {
  // which boxes close and what stands for an id are the query's, as for what the diagram shows (DS-127)
  auto visible = [&](const std::string& id) { return cut.standsFor(id); };

  std::vector<drift::core::render::IrNode> nodes;
  for (drift::core::render::IrNode n : doc.nodes) {
    const std::string id = n.id;
    if (visible(id) != id) continue;
    if (cut.closed(id)) {
      // closed: a box that shows only what it offers, its public children, as the model's tree holds them (DS-506)
      std::vector<const model::Entity*> children;
      const model::Index index = model_.index();
      std::set<std::string> taken;
      const auto take = [&](const std::string& child) {
        const model::Entity& e = *model_.find(child);
        if (!e.expected && e.field("visibility") != "-" && taken.insert(child).second) children.push_back(&e);
      };
      for (const char* kind : {"interface", "module", "package", "class", "enum", "function"})
        for (const std::string& child : index.childrenOfKind(id, kind)) take(child);
      // an interface written in a package hangs from no box in the tree: it is found where it is declared, in the
      // package's scope, as its identity says (DS-506)
      for (const std::string& member : index.members(model::Scope::inside(model::Identity(id)).text())) {
        const model::Entity* e = model_.find(member);
        if (e && e->kind == model::Kind::Interface && index.parent(member).empty()) take(member);
      }
      // grouped by what they are, in one order for every box, and each group by name: a closed box reads as a
      // class does, a compartment for each kind of thing it offers (DS-244)
      n.kind = "box";
      std::vector<std::vector<std::string>> sections;
      std::vector<std::string> kinds;
      for (const char* kind : {"package", "namespace", "interface", "class", "dataclass", "enum", "function"}) {
        std::vector<std::string> names;
        for (const model::Entity* c : children)
          if (classifierOf(*c) == kind) names.push_back(displayName(*c));
        if (names.empty()) continue;
        std::sort(names.begin(), names.end());
        sections.push_back(names);
        kinds.push_back(kind);
      }
      if (!sections.empty()) {
        n.sections = sections;
        n.sectionKinds = kinds;
      }
    }
    nodes.push_back(n);
  }

  // an edge that loses an end to a closed box is lifted to it, and says which of the two bonds it is
  std::vector<drift::core::render::IrEdge> edges;
  std::set<std::string> lifted;
  // what two drawn things already say of each other as they are is not said again by what is lifted to them: a
  // message written between two boxes and a call of the detail below are one use (DS-246)
  for (const drift::core::render::IrEdge& e : doc.edges) {
    const auto bond = e.refs.find("bond");
    if (visible(e.from) == e.from && visible(e.to) == e.to && bond != e.refs.end()) lifted.insert(e.from + "|" + e.to + "|" + bond->second);
  }
  // what a lifted arrow is made of: the interfaces of the box it reaches that the box it leaves goes through, each
  // with the operations asked of it (DS-266). The arrow says it when pointed at
  std::map<std::string, std::map<std::string, std::set<std::string>>> through;
  // the module map (DS-676): an arrow between two boxes says the functions of the one it reaches that the one it leaves
  // calls, its public boundary as it is used
  std::map<std::string, std::set<std::string>> functions;
  // both are read only for the ends an arrow has, so only the relations that leave what stands for such an end are
  // read: the end itself, and what a closed one holds, by its identity (DS-942). Not every one of the model: what
  // they say is kept in sets, so the order they are read in says nothing
  std::set<std::string> ends;
  for (const drift::core::render::IrNode& n : nodes) ends.insert(n.id);
  for (const drift::core::render::IrEdge& e : doc.edges) {
    ends.insert(visible(e.from));
    ends.insert(visible(e.to));
  }
  std::set<std::string> sources;
  for (const std::string& end : ends) {
    sources.insert(end);
    if (!cut.closed(end)) continue;
    // what it holds is written under it, `box::` or `box@`, and nothing else that starts with its name (m1, not m10)
    const std::map<std::string, model::Entity>& entities = model_.entities();
    for (const std::string& under : {end + "::", end + "@"})
      for (auto it = entities.lower_bound(under); it != entities.end() && it->first.compare(0, under.size(), under) == 0; ++it)
        sources.insert(it->first);
  }
  std::vector<model::Relation> read;
  for (const std::string& source : sources)
    for (const model::Relation& r : model_.index().from(source))
      if (r.kind == "consumes" || r.kind == "uses" || r.kind == "calls") read.push_back(r);
  for (const auto& r : read) {
    const model::Entity* target = model_.find(r.to);
    if (!target) continue;
    if (r.kind == "calls" && target->kind == model::Kind::Function) {
      const std::string from = visible(r.from), to = visible(target->id);
      if (from != to && to != target->id) functions[from + "|" + to].insert(target->name);
      continue;
    }
    const model::Entity* interface = target->kind == model::Kind::Interface ? target : model_.find(model::Scope(r.to).outer().text());
    if (!interface || interface->kind != model::Kind::Interface) continue;
    const std::string from = visible(r.from), to = visible(interface->id);
    if (from == to) continue;
    auto& operations = through[from + "|" + to][interface->name];
    if (target != interface) operations.insert(target->name);
  }
  auto crossed = [&](const std::string& from, const std::string& to) {
    std::string said;
    const auto at = through.find(from + "|" + to);
    if (at == through.end()) return said;
    for (const auto& [interface, operations] : at->second) {
      said += (said.empty() ? "" : "\n") + interface;
      std::string list;
      for (const auto& operation : operations) list += (list.empty() ? "" : ", ") + operation;
      if (!list.empty()) said += ": " + list;
    }
    return said;
  };
  const auto bondOf = [](const drift::core::render::IrEdge& e, const std::string& otherwise) {
    const auto bond = e.refs.find("bond");
    return bond == e.refs.end() ? otherwise : bond->second;
  };
  for (drift::core::render::IrEdge e : doc.edges) {
    const std::string from = visible(e.from);
    const std::string to = visible(e.to);
    // what happens inside a closed box stays inside it; what a class holds of its own type is drawn (DS-845)
    if (from == to && (from != e.from || to != e.to || bondOf(e, "") != "structural")) continue;
    if (from != e.from || to != e.to) {
      // lifted, a relation is one of two things, a use or a structural bond: one arrow of each at most (DS-230)
      const std::string bond = bondOf(e, "uses");
      if (!lifted.insert(from + "|" + to + "|" + bond).second) continue;
      e = drift::core::render::IrEdge::between(from, to, bond == "structural" ? "association" : "dependency");
      e.refs["bond"] = bond;
    }
    // between two boxes, a use says which interfaces it goes through, lifted or written between them as they are
    const bool structural = bondOf(e, "") == "structural";
    if (!structural && e.title.empty() && !crossed(from, to).empty()) e.title = crossed(from, to);
    const auto called = functions.find(from + "|" + to);
    if (!structural && e.label.empty() && called != functions.end()) {
      std::string list;
      for (const auto& f : called->second) list += (list.empty() ? "" : "\n") + f;  // one a line: a label wraps nowhere
      e.label = list;
    }
    edges.push_back(e);
  }
  doc.nodes = nodes;
  doc.edges = edges;
  return doc;
}

bool ClassProjector::isBox(const model::Entity& e) {
  return e.kind == model::Kind::Class || e.kind == model::Kind::Enum || e.kind == model::Kind::Function || e.kind == model::Kind::Interface;
}

std::string ClassProjector::displayName(const model::Entity& e) {
  const std::string params = e.kind == model::Kind::Class ? e.field("params") : "";  // a function's params are its signature
  return params.empty() ? e.name : e.name + "<" + params + ">";
}

std::string ClassProjector::memberLine(const model::Entity& m) {
  std::string line = m.field("visibility");
  if (!line.empty()) line += " ";
  for (const auto& f : m.flags) {
    if (f == "abstract" || f == "static" || f == "const") line += f + " ";
  }
  if (m.kind == model::Kind::Attribute) {
    line += m.name + ": " + m.field("type");
    const std::string def = m.field("default");
    if (!def.empty()) line += " = " + def;
    return line;
  }
  line += m.name + "(" + m.field("params") + ")";
  const std::string returns = m.field("returns");
  if (!returns.empty()) line += " -> " + returns;
  // what it may fail with, as its signature says it (DIA-07); "fails nothing" promises nothing to draw
  const std::string fails = m.field("fails");
  if (!fails.empty() && fails != "nothing") line += " fails " + fails;
  return line;
}

std::string ClassProjector::classifierOf(const model::Entity& e) {
  if (e.kind == model::Kind::Package) return "package";
  if (e.kind == model::Kind::Module) return "namespace";
  if (e.kind == model::Kind::Function) return "function";
  if (e.kind == model::Kind::Enum) return "enum";
  if (e.kind == model::Kind::Interface) return "interface";
  return e.has("dataclass") ? "dataclass" : "class";
}

std::string ClassProjector::edgeKind(const std::string& relation) {
  if (relation == "inherits") return "inheritance";
  if (relation == "owns") return "composition";
  if (relation == "refs" || relation == "shares") return "aggregation";
  if (relation == "uses" || relation == "bounded-by" || relation == "consumes" || relation == "sends")
    return "dependency";  // @consumes is drawn (DS-219)
  if (relation == "realises") return "realization";
  return "";
}

}  // namespace render
}  // namespace ds
}  // namespace drift
