#include "drift/ds/scene/Projection.hpp"

#include <algorithm>
#include <set>
#include <unordered_map>

#include "drift/core/text/Text.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/ModuleVariables.hpp"
#include "drift/ds/model/WrittenType.hpp"
#include "drift/ds/scene/SceneWords.hpp"

namespace drift {
namespace ds {
namespace scene {

Projection::Projection(const model::Model& model, const model::Metamodel& metamodel, bool lean)
    : metamodel_(metamodel), lean_(lean), words_(SceneWords::declared(metamodel)) {
  for (const auto& pair : model.entities()) {
    const model::Entity& e = pair.second;
    if (!e.expected) byScope_[e.scope].push_back(&e);
  }
  // each entity's language: its own box's, or the nearest box around it that says one, as the checker derived them
  // (Derivation annotates every package and module); a box of the scene carries it (DS-1264)
  for (const auto& pair : model.entities()) {
    std::set<std::string> seen;
    for (const model::Entity* e = &pair.second; e && seen.insert(e->id).second; e = model.find(model::Scope(e->scope).box().text())) {
      const std::string& language = e->field("language");
      if (language.empty()) continue;
      language_[pair.first] = language;
      break;
    }
  }
  for (const auto& r : model.index().relationsOfKinds({"satisfies", "constrained-by", "inherits", "realises"})) {
    if (r.kind == "satisfies" || r.kind == "constrained-by") linked_[r.from].push_back(r.to);
    if (r.kind == "inherits" || r.kind == "realises") bases_[r.from].push_back(r.to);
  }
  root_.arrangement = drift::core::layout::Frame::Arrangement::Shelves;
  root_.gap = kTopGap;
  root_.factor = 1.6;
  for (const model::Entity* e : children("")) {
    if (e->kind == model::Kind::Package) root_.kids.push_back(package(*e, ""));
  }
}

const drift::core::layout::Frame& Projection::root() const { return root_; }

const std::map<std::string, drift::core::scene::Node>& Projection::nodes() const { return nodes_; }

std::vector<std::string> Projection::reading() const {
  std::vector<std::string> out;
  std::vector<std::string> stack{""};  // depth first, a node before its children, the children of each in order
  while (!stack.empty()) {
    const std::string at = stack.back();
    stack.pop_back();
    if (!at.empty()) out.push_back(at);
    const auto kids = read_.find(at);
    if (kids != read_.end()) stack.insert(stack.end(), kids->second.rbegin(), kids->second.rend());
  }
  return out;
}

// the sizes below, as driftcore's placer reads them: the same boxes, measured by ds, arranged by the core (DS-1346)
drift::core::scene::PlacementProfile Projection::profile() {
  drift::core::scene::PlacementProfile p;
  p.unit.head = kHead;
  p.unit.step = kRow;
  p.unit.rowH = kRow;
  p.unit.pad = kUnitPadBottom;
  p.unit.minW = kUnitMinW;
  p.unit.maxW = kUnitMaxW;
  p.iface.head = 56;  // its operations start below its name, one every kOperationRow, each inset by 10
  p.iface.step = kOperationRow;
  p.iface.rowH = 22;
  p.iface.inset = 10;
  p.iface.pad = 20;
  p.iface.fixedW = kInterfaceW;
  p.root.gap = kTopGap;
  p.root.factor = 1.6;
  p.package.left = kPackagePad;
  p.package.top = kPackageHead;
  p.package.right = kPackagePad;
  p.package.bottom = kPackagePad;
  p.package.gap = kBoxGap;
  p.package.factor = 1.6;
  p.package.portLeft = kLeftForInterfaces;
  p.package.portTop = kPackageHead + 40;
  p.package.portGap = 20;
  p.module.left = kModulePad;
  p.module.top = kModuleHead;
  p.module.right = kModulePad;
  p.module.bottom = kModulePad;
  p.module.gap = kUnitGap;
  p.module.factor = 1.5;
  p.module.atLeast = 260;
  p.treeDrop = kTreeGap;
  p.treeGap = kUnitGap;
  p.inherits = {"inherits", "realises"};  // a unit hangs under what it inherits from or realises, as bases_ reads them
  p.roomForModules = false;
  return p;
}

drift::core::layout::Frame Projection::package(const model::Entity& e, const std::string& parent) {
  drift::core::layout::Frame f;
  f.id = e.id;
  f.arrangement = drift::core::layout::Frame::Arrangement::Shelves;
  for (const model::Entity* k : children(e.id + "@")) {
    if (k->kind == model::Kind::Package) f.kids.push_back(package(*k, e.id));
    if (k->kind == model::Kind::Module) f.kids.push_back(module(*k, e.id));
    if (k->kind == model::Kind::Interface) f.ports.push_back(interface(*k, e.id));
  }
  order(f.kids);
  f.gap = kBoxGap;
  f.factor = 1.6;
  f.left = f.ports.empty() ? kPackagePad : kLeftForInterfaces;
  f.top = kPackageHead;
  f.right = kPackagePad;
  f.bottom = kPackagePad;
  f.portTop = kPackageHead + 40;  // the interfaces on the border, as ports of the package
  f.portGap = 20;
  node(e.id, "package", parent, e.name, "package", "+", e.id).measures.head =
      static_cast<double>(drift::core::text::characters(e.name)) * kBoxCharWidth + kBoxHeadRoom;
  return f;
}

drift::core::layout::Frame Projection::module(const model::Entity& e, const std::string& parent) {
  std::vector<drift::core::layout::Frame> units, boxes, offered;  // offered: the module's own interfaces
  std::vector<const model::Entity*> kids(children(e.id).begin(), children(e.id).end());
  std::stable_sort(kids.begin(), kids.end(), [](const model::Entity* a, const model::Entity* b) {
    const bool aPriv = visibility(*a) == "-", bPriv = visibility(*b) == "-";
    if (aPriv != bPriv) return bPriv;
    const bool aFn = a->kind == model::Kind::Function, bFn = b->kind == model::Kind::Function;
    if (aFn != bFn) return bFn;
    return a->name.size() > b->name.size();
  });
  // a module's variables are its attributes, as written: one box in it (DS-26), listed as the class diagram lists them
  const std::vector<const model::Entity*> variables = model::ModuleVariables::of(kids);  // (DS-983)
  if (!variables.empty()) units.push_back(this->variables(e, variables, e.id));
  for (const model::Entity* k : kids) {
    if (k->kind == model::Kind::Module) boxes.push_back(module(*k, e.id));
    if (k->kind == model::Kind::Interface) offered.push_back(interface(*k, e.id));
    if (k->kind == model::Kind::Class || k->kind == model::Kind::Function || k->kind == model::Kind::Enum) units.push_back(unit(*k, e.id));
  }
  std::stable_sort(units.begin(), units.end(),
                   [](const drift::core::layout::Frame& a, const drift::core::layout::Frame& b) { return a.h > b.h; });
  // the taxonomy shapes the module: every tree of inheritance is one block, base above
  const auto base = taxonomy(units);
  std::map<std::string, std::vector<std::string>> below;
  for (const drift::core::layout::Frame& u : units) {
    const auto b = base.find(u.id);
    if (b != base.end()) below[b->second].push_back(u.id);
  }
  std::vector<std::string> written;
  std::map<std::string, drift::core::layout::Frame> byId;
  for (drift::core::layout::Frame& u : units) {
    written.push_back(u.id);
    byId[u.id] = std::move(u);
  }
  std::vector<drift::core::layout::Frame> blocks;
  for (const std::string& id : written) {
    if (!base.count(id)) blocks.push_back(tree(std::move(byId.at(id)), byId, below));
  }
  std::stable_sort(blocks.begin(), blocks.end(), [](const drift::core::layout::Frame& a, const drift::core::layout::Frame& b) {
    const bool aTree = a.arrangement == drift::core::layout::Frame::Arrangement::Tree,
               bTree = b.arrangement == drift::core::layout::Frame::Arrangement::Tree;
    return aTree != bTree ? aTree : false;
  });
  drift::core::layout::Frame f;
  f.id = e.id;
  f.arrangement = drift::core::layout::Frame::Arrangement::Shelves;
  f.kids = std::move(offered);  // what the module offers reads first
  for (drift::core::layout::Frame& b : blocks) f.kids.push_back(std::move(b));
  for (drift::core::layout::Frame& b : boxes) f.kids.push_back(std::move(b));
  f.gap = kUnitGap;
  f.atLeast = 260;
  f.factor = 1.5;
  f.left = kModulePad;
  f.top = kModuleHead;
  f.right = kModulePad;
  f.bottom = kModulePad;
  node(e.id, "module", parent, e.name, "module", visibility(e), e.id).measures.head =
      static_cast<double>(drift::core::text::characters(e.name)) * kBoxCharWidth + kBoxHeadRoom;
  return f;
}

drift::core::layout::Frame Projection::interface(const model::Entity& e, const std::string& parent) {
  drift::core::layout::Frame f = leaf(e.id, kInterfaceW, 0);
  double y = 56;
  for (const model::Entity* op : children(e.id)) {
    if (op->kind != model::Kind::Operation) continue;
    std::string command = op->field("command");
    command = command.substr(0, command.find(" ["));
    drift::core::scene::Node& row = node(op->id, "row", e.id, "", "operation", "+", op->id);
    row.member = drift::core::scene::Member{op->name, std::nullopt, "", "", "", command};
    row.label = words_.label(row);  // the core composes it from its parts (DS-1335)
    row.measures.text = textWidth(row.label);
    row.measures.name = textWidth(op->name);
    f.kids.push_back(leaf(op->id, kInterfaceW - 20, 22));
    f.at.push_back({10, y});
    y += kOperationRow;
  }
  f.h = y + 20;
  node(e.id, "interface", parent, e.name, "interface", "+", e.id).measures.head =
      titleWidth(static_cast<double>(drift::core::text::characters(e.name)));
  return f;
}

drift::core::layout::Frame Projection::unit(const model::Entity& e, const std::string& parent) {
  struct Row {  // a member, a value or a function's signature, with its parts and tags (DS-1335)
    std::string id, label, stereotype, vis, from;
    drift::core::scene::Member member;
    std::vector<drift::core::scene::Tag> tags;
  };
  std::vector<Row> rows;
  if (e.kind == model::Kind::Function) {
    rows.push_back({e.id + "#sig", "", "signature", "+", "", call(e.name, e.params, e.field("returns")), {}});
  } else if (e.kind == model::Kind::Enum) {
    const std::string values = e.field("values");
    size_t start = 0;
    while (start < values.size()) {
      size_t end = values.find(',', start);
      if (end == std::string::npos) end = values.size();
      std::string v = values.substr(start, end - start);
      v.erase(0, v.find_first_not_of(' '));
      v.erase(v.find_last_not_of(' ') + 1);
      if (!v.empty())
        rows.push_back({e.id + "::" + v, "", "value", "+", "", drift::core::scene::Member{v, std::nullopt, "", "", "", ""}, {}});
      start = end + 1;
    }
  } else {
    std::vector<const model::Entity*> members;
    for (const model::Entity* m : children(e.id)) {
      if (m->kind == model::Kind::Attribute || m->kind == model::Kind::Method || m->kind == model::Kind::Operator) members.push_back(m);
    }
    std::stable_sort(members.begin(), members.end(), [](const model::Entity* a, const model::Entity* b) {
      const bool aAttr = a->kind == model::Kind::Attribute, bAttr = b->kind == model::Kind::Attribute;
      if (aAttr != bAttr) return aAttr;
      return a->location.line < b->location.line;
    });
    for (const model::Entity* m : members) {
      const std::string vis = visibility(*m);
      if (lean_ && vis == "-") continue;
      rows.push_back({m->id, "", metamodel_.nameOf(m->kind), vis, m->id, member(*m), flags(*m)});
    }
  }
  for (Row& r : rows) r.label = label(r.stereotype, r.vis, r.member, r.tags);  // the core composes it (DS-1335)
  double title = static_cast<double>(drift::core::text::characters(e.name));
  const auto bases = bases_.find(e.id);  // a header may name what it inherits from: Console ◁ Channel
  if (bases != bases_.end())
    for (const auto& b : bases->second) title += static_cast<double>(drift::core::text::characters(b.substr(b.rfind(':') + 1))) * 0.85 + 3;
  double widest = title * kTitleScale + kTitleRoom;
  for (const auto& r : rows) widest = std::max(widest, static_cast<double>(drift::core::text::characters(r.label)));
  const double w = std::max(kUnitMinW, std::min(kUnitMaxW, widest * kCharWidth + kTextRoom));
  drift::core::layout::Frame f = leaf(e.id, w, kHead + static_cast<double>(rows.size()) * kRow + kUnitPadBottom);
  for (size_t i = 0; i < rows.size(); ++i) {
    drift::core::scene::Node& row = node(rows[i].id, "row", e.id, rows[i].label, rows[i].stereotype, rows[i].vis, rows[i].from);
    row.member = rows[i].member;
    row.tags = rows[i].tags;
    row.measures.text = textWidth(rows[i].label);
    row.measures.name = textWidth(nameOf(rows[i].label));
    f.kids.push_back(leaf(rows[i].id, w, kRow));
    f.at.push_back({0, kHead + static_cast<double>(i) * kRow});
  }
  // the head as ds writes it, its bases after its name (OrthogonalRouter ◁ IRouter): no one else can tell its width
  drift::core::scene::Node& box = node(e.id, "unit", parent, e.name, stereotypeOf(e), visibility(e), e.id);
  box.measures.head = titleWidth(title);
  box.tags = stereotypes(e);
  if (contract(e)) box.role = drift::core::scene::Role::Contract;
  return f;
}

drift::core::layout::Frame Projection::variables(const model::Entity& e, std::vector<const model::Entity*> rows,
                                                 const std::string& parent) {
  // the box of a module's variables: named after it, «variables», each one a row as a class's attribute is, in the
  // order ModuleVariables gives them, as written (DS-26, DS-983)
  const std::string id = e.id + "#variables";
  std::vector<std::string> labels;
  const double title = static_cast<double>(drift::core::text::characters(e.name));
  double widest = title * kTitleScale + kTitleRoom;
  for (const model::Entity* m : rows) {
    labels.push_back(label("attribute", visibility(*m), member(*m), flags(*m)));
    widest = std::max(widest, static_cast<double>(drift::core::text::characters(labels.back())));
  }
  const double w = std::max(kUnitMinW, std::min(kUnitMaxW, widest * kCharWidth + kTextRoom));
  drift::core::layout::Frame f = leaf(id, w, kHead + static_cast<double>(rows.size()) * kRow + kUnitPadBottom);
  for (size_t i = 0; i < rows.size(); ++i) {
    drift::core::scene::Node& row = node(rows[i]->id, "row", id, labels[i], "attribute", visibility(*rows[i]), rows[i]->id);
    row.member = member(*rows[i]);
    row.tags = flags(*rows[i]);
    row.measures.text = textWidth(labels[i]);
    row.measures.name = textWidth(nameOf(labels[i]));
    f.kids.push_back(leaf(rows[i]->id, w, kRow));
    f.at.push_back({0, kHead + static_cast<double>(i) * kRow});
  }
  node(id, "unit", parent, e.name, "variables", visibility(e), e.id).measures.head = titleWidth(title);
  return f;
}

drift::core::layout::Frame Projection::tree(drift::core::layout::Frame base, std::map<std::string, drift::core::layout::Frame>& units,
                                            const std::map<std::string, std::vector<std::string>>& below) {
  const auto kids = below.find(base.id);
  if (kids == below.end()) return base;
  drift::core::layout::Frame block;
  block.id = base.id + "#tree";
  block.arrangement = drift::core::layout::Frame::Arrangement::Tree;
  block.gap = kUnitGap;
  block.drop = kTreeGap;
  block.kids.push_back(std::move(base));
  for (const auto& k : kids->second) block.kids.push_back(tree(std::move(units.at(k)), units, below));
  return block;
}

std::map<std::string, std::string> Projection::taxonomy(const std::vector<drift::core::layout::Frame>& units) const {
  std::set<std::string> here;
  for (const drift::core::layout::Frame& u : units) here.insert(u.id);
  std::map<std::string, std::string> base;
  for (const drift::core::layout::Frame& u : units) {
    const auto it = bases_.find(u.id);
    if (it == bases_.end()) continue;
    for (const auto& b : it->second) {
      if (b == u.id || !here.count(b)) continue;
      std::string up = b;  // never under one of its own descendants
      while (base.count(up) && up != u.id) up = base.at(up);
      if (up == u.id) continue;
      base[u.id] = b;
      break;
    }
  }
  return base;
}

// Each inheritance is read once, as the boxes it joins; then the first box in the order written that waits for none
// of the boxes left is taken, and when every box left waits for another (a cycle) the first one left is, so the
// order written is kept.
void Projection::order(std::vector<drift::core::layout::Frame>& boxes) const {
  std::unordered_map<std::string, std::vector<size_t>> at;  // the boxes by their identity
  for (size_t i = 0; i < boxes.size(); ++i) at[boxes[i].id].push_back(i);
  const auto holders = [&](const std::string& id) {  // the boxes an identity is inside: its prefixes that end before a ::
    std::vector<size_t> out;
    for (size_t p = id.find("::"); p != std::string::npos; p = id.find("::", p + 1)) {
      const auto it = at.find(id.substr(0, p));
      if (it != at.end()) out.insert(out.end(), it->second.begin(), it->second.end());
    }
    return out;
  };
  std::vector<std::set<size_t>> waits(boxes.size());  // the boxes each box inherits from
  for (const auto& pair : bases_) {
    const std::vector<size_t> heirs = holders(pair.first);
    if (heirs.empty()) continue;
    for (const auto& b : pair.second)
      for (const size_t j : holders(b))
        for (const size_t i : heirs)
          if (i != j) waits[i].insert(j);
  }
  std::vector<size_t> left(boxes.size());  // how many of the boxes not yet taken each box waits for
  std::vector<std::vector<size_t>> waitedBy(boxes.size());
  std::set<size_t> untaken, ready;
  for (size_t i = 0; i < boxes.size(); ++i) {
    left[i] = waits[i].size();
    for (const size_t j : waits[i]) waitedBy[j].push_back(i);
    untaken.insert(i);
    if (left[i] == 0) ready.insert(i);
  }
  std::vector<drift::core::layout::Frame> done;
  done.reserve(boxes.size());
  while (!untaken.empty()) {
    const size_t pick = ready.empty() ? *untaken.begin() : *ready.begin();
    untaken.erase(pick);
    ready.erase(pick);
    done.push_back(std::move(boxes[pick]));
    for (const size_t i : waitedBy[pick])
      if (--left[i] == 0 && untaken.count(i)) ready.insert(i);
  }
  boxes = std::move(done);
}

const std::vector<const model::Entity*>& Projection::children(const std::string& scope) const {
  static const std::vector<const model::Entity*> none;
  const auto it = byScope_.find(scope);
  return it == byScope_.end() ? none : it->second;
}

drift::core::scene::Node& Projection::node(const std::string& id, const std::string& kind, const std::string& parent,
                                           const std::string& label, const std::string& stereotype, const std::string& vis,
                                           const std::string& linkedFrom) {
  const auto made = nodes_.find(id);
  if (made == nodes_.end()) read_[parent].push_back(id);  // read in the order its parent reads it
  drift::core::scene::Node& n = nodes_[id];
  n.id = id;
  n.kind = kind;
  n.parent = parent;
  n.label = label;
  n.stereotype = stereotype;
  n.visibility = vis;
  if (kind != "row") {  // a box says its language; a member row is its box's (DS-1264)
    const auto language = language_.find(id);
    if (language != language_.end()) n.language = language->second;
  }
  const auto linked = linked_.find(linkedFrom);
  if (linked != linked_.end()) n.requirements = linked->second;
  return n;
}

std::string Projection::stereotypeOf(const model::Entity& e) const {
  if (e.has("dataclass")) return "dataclass";
  const std::string derived = e.field("stereotypes");
  if (derived.find("abstract") != std::string::npos) return "abstract";
  return metamodel_.nameOf(e.kind);
}

drift::core::layout::Frame Projection::leaf(const std::string& id, double w, double h) {
  drift::core::layout::Frame f;
  f.id = id;
  f.w = w;
  f.h = h;
  return f;
}

std::string Projection::visibility(const model::Entity& e) { return e.field("visibility") == "-" ? "-" : "+"; }

double Projection::textWidth(const std::string& text) {
  return static_cast<double>(drift::core::text::characters(text)) * kCharWidth + kTextRoom;
}

double Projection::titleWidth(double characters) { return (characters * kTitleScale + kTitleRoom) * kCharWidth + kTextRoom; }

std::string Projection::nameOf(const std::string& label) {
  std::string name = label;
  if (name.size() > 2 && (name[0] == '+' || name[0] == '-') && name[1] == ' ') name = name.substr(2);
  return name.substr(0, name.find_first_of("(:"));
}

drift::core::scene::Member Projection::call(const std::string& name, const std::vector<model::Param>& params, const std::string& returns) {
  drift::core::scene::Member m;
  m.name = name;
  m.params = std::vector<std::string>{};
  for (const auto& p : params) m.params->push_back(p.name);
  if (!returns.empty()) m.type = model::WrittenType(returns).unqualified();  // the return as written: void, None, whatever the code says
  return m;
}

drift::core::scene::Member Projection::member(const model::Entity& m) {
  if (m.kind != model::Kind::Attribute) return call(m.name, m.params, m.field("returns"));
  drift::core::scene::Member out;
  out.name = m.name;
  out.type = model::WrittenType(m.field("type")).unqualified();
  return out;
}

std::vector<drift::core::scene::Tag> Projection::flags(const model::Entity& m) {
  static const std::vector<std::string> kFlags = {"abstract", "static", "const", "constructor", "destructor", "many", "optional"};
  std::vector<drift::core::scene::Tag> out;
  for (const std::string& f : kFlags)
    if (m.has(f)) out.push_back({f, ""});
  return out;
}

std::vector<drift::core::scene::Tag> Projection::stereotypes(const model::Entity& e) {
  std::vector<drift::core::scene::Tag> out;
  const std::string derived = e.field("stereotypes");  // value, abstract, equatable...: the checker's, comma separated
  size_t start = 0;
  while (start < derived.size()) {
    size_t end = derived.find(',', start);
    if (end == std::string::npos) end = derived.size();
    std::string t = derived.substr(start, end - start);
    t.erase(0, t.find_first_not_of(' '));
    t.erase(t.find_last_not_of(' ') + 1);
    if (!t.empty()) out.push_back({t, ""});
    start = end + 1;
  }
  return out;
}

bool Projection::contract(const model::Entity& e) const {
  if (e.kind != model::Kind::Class) return false;  // a class whose methods are all abstract is a contract (DS-1335)
  int methods = 0;
  for (const model::Entity* m : children(e.id)) {
    if (m->kind != model::Kind::Method || m->has("constructor") || m->has("destructor")) continue;
    if (!m->has("abstract")) return false;
    ++methods;
  }
  return methods > 0;
}

std::string Projection::label(const std::string& stereotype, const std::string& vis, const drift::core::scene::Member& member,
                              const std::vector<drift::core::scene::Tag>& tags) const {
  drift::core::scene::Node n;
  n.kind = "row";
  n.stereotype = stereotype;
  n.visibility = vis;
  n.member = member;
  n.tags = tags;
  return words_.label(n);
}

}  // namespace scene
}  // namespace ds
}  // namespace drift
