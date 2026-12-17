#include "drift/ds/model/Index.hpp"

#include <algorithm>
#include <set>

#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace model {

std::uint32_t Index::first(const RelationChains& table, const std::string& key) const {
  const auto name = model_.indexed_.names.find(key);  // a key no relation names is no name, and no list
  return name == drift::core::memory::Strings::none() ? RelationChains::kEnd : table.first(name);
}

std::vector<std::size_t> Index::positions(const RelationChains& table, const std::string& key) const {
  std::vector<std::size_t> out;
  for (std::uint32_t at = first(table, key); at != RelationChains::kEnd; at = table.after(at)) out.push_back(at);
  return out;
}

std::vector<Relation> Index::at(const RelationChains& table, const std::string& key) const {
  std::vector<Relation> out;
  for (std::uint32_t at = first(table, key); at != RelationChains::kEnd; at = table.after(at)) out.push_back(model_.relations_[at]);
  return out;
}

std::vector<Relation> Index::atOfKind(const RelationChains& table, const std::string& key, const std::string& kind) const {
  std::vector<Relation> out;
  for (std::uint32_t at = first(table, key); at != RelationChains::kEnd; at = table.after(at))
    if (model_.relations_[at].kind == kind) out.push_back(model_.relations_[at]);
  return out;
}

std::vector<Relation> Index::from(const std::string& id) const { return at(model_.indexed_.from, id); }

std::vector<Relation> Index::to(const std::string& id) const { return at(model_.indexed_.to, id); }

std::vector<Relation> Index::fromOfKind(const std::string& id, const std::string& kind) const {
  return atOfKind(model_.indexed_.from, id, kind);
}

std::vector<Relation> Index::toOfKind(const std::string& id, const std::string& kind) const {
  return atOfKind(model_.indexed_.to, id, kind);
}

std::vector<Relation> Index::touching(const std::string& id) const {
  // the two lists are in the order stated: merged, a relation from an entity to itself comes once
  const RelationChains& leaving = model_.indexed_.from;
  const RelationChains& reaching = model_.indexed_.to;
  std::uint32_t a = first(leaving, id), b = first(reaching, id);
  std::vector<Relation> out;
  while (a != RelationChains::kEnd || b != RelationChains::kEnd) {
    if (b == RelationChains::kEnd || (a != RelationChains::kEnd && a < b)) {
      out.push_back(model_.relations_[a]);
      a = leaving.after(a);
    } else if (a == RelationChains::kEnd || b < a) {
      out.push_back(model_.relations_[b]);
      b = reaching.after(b);
    } else {  // the same relation, by both ends
      out.push_back(model_.relations_[a]);
      a = leaving.after(a);
      b = reaching.after(b);
    }
  }
  return out;
}

std::vector<Relation> Index::ofKind(const std::string& kind) const { return at(model_.indexed_.kind, kind); }

std::vector<Relation> Index::ofKinds(const std::vector<std::string>& kinds) const {
  // each kind's positions are in the order stated: together, sorted, they are again
  std::vector<std::size_t> merged;
  for (const auto& kind : kinds) {
    const std::vector<std::size_t> some = positions(model_.indexed_.kind, kind);
    merged.insert(merged.end(), some.begin(), some.end());
  }
  std::sort(merged.begin(), merged.end());
  std::vector<Relation> out;
  out.reserve(merged.size());
  for (const std::size_t position : merged) out.push_back(model_.relations_[position]);
  return out;
}

std::vector<Relation> Index::all() const { return model_.relations_; }

void Index::visitAll(const std::function<void(const Relation&)>& visit) const {
  for (const Relation& r : model_.relations_) visit(r);
}

void Index::visitReaching(const std::set<std::string>& ids, const std::function<void(const Relation&)>& visit) const {
  // each identity's positions are in the order stated, and a relation reaches one identity: together, sorted, they
  // are the model's order again, each relation once
  std::vector<std::size_t> merged;
  for (const auto& id : ids)
    for (std::uint32_t at = first(model_.indexed_.to, id); at != RelationChains::kEnd; at = model_.indexed_.to.after(at))
      merged.push_back(at);
  std::sort(merged.begin(), merged.end());
  for (const std::size_t position : merged) visit(model_.relations_[position]);
}

void Index::visitOfKind(const std::string& kind, const std::function<void(const Relation&)>& visit) const {
  const RelationChains& table = model_.indexed_.kind;
  for (std::uint32_t at = first(table, kind); at != RelationChains::kEnd; at = table.after(at)) visit(model_.relations_[at]);
}

void Index::visitFrom(const std::string& id, const std::function<void(const Relation&)>& visit) const {
  const RelationChains& table = model_.indexed_.from;
  for (std::uint32_t at = first(table, id); at != RelationChains::kEnd; at = table.after(at)) visit(model_.relations_[at]);
}

RelationRange Index::in(const RelationChains& table, const std::string& key, const std::string& kind) const {
  const std::uint32_t at = first(table, key);
  if (at == RelationChains::kEnd) return RelationRange();
  return RelationRange(model_.relations_, at, table.next(), kind, &model_.relationsMoved_);
}

RelationRange Index::relationsFrom(const std::string& id) const { return in(model_.indexed_.from, id, ""); }

RelationRange Index::relationsTo(const std::string& id) const { return in(model_.indexed_.to, id, ""); }

RelationRange Index::relationsFromOfKind(const std::string& id, const std::string& kind) const {
  return in(model_.indexed_.from, id, kind);
}

RelationRange Index::relationsToOfKind(const std::string& id, const std::string& kind) const { return in(model_.indexed_.to, id, kind); }

RelationRange Index::relationsOfKind(const std::string& kind) const { return in(model_.indexed_.kind, kind, ""); }

RelationRange Index::relationsOfKinds(const std::vector<std::string>& kinds) const {
  // each kind's positions are in the order stated: together, sorted, they are again; the range keeps the merge
  std::vector<std::size_t> merged;
  for (const auto& kind : kinds)
    for (std::uint32_t at = first(model_.indexed_.kind, kind); at != RelationChains::kEnd; at = model_.indexed_.kind.after(at))
      merged.push_back(at);
  std::sort(merged.begin(), merged.end());
  return RelationRange(model_.relations_, std::move(merged), &model_.relationsMoved_);
}

std::size_t Index::count() const { return model_.relations_.size(); }

std::vector<std::string> Index::members(const std::string& scope) const { return model_.indexed_.declared.members(scope); }

std::vector<std::string> Index::scopedUnder(const std::string& prefix) const {
  tree();  // a change drops what was read before, and the scopes with it
  Indexed& indexed = model_.indexed_;
  if (indexed.byScope.empty())
    for (const auto& pair : model_.entities()) indexed.byScope[pair.second.scope].push_back(pair.first);
  std::vector<std::string> out;
  for (auto it = indexed.byScope.lower_bound(prefix); it != indexed.byScope.end() && it->first.rfind(prefix, 0) == 0; ++it)
    out.insert(out.end(), it->second.begin(), it->second.end());
  return out;
}

std::string Index::revisionOf(const std::string& artefact) const { return model_.indexed_.declared.revisionOf(artefact); }

std::vector<std::string> Index::named(const std::string& package, const std::string& name) const {
  return model_.indexed_.declared.named(package, name);
}

// What holds what is a tree: a link that would close a cycle (a model a syntax error left half
// bound can say a holds b and b holds a) is left out, so every walk up or down it ends. The
// contains relations say it first, in the order stated; then the scope of what none of them holds. A
// capture (@contains, DS-950) is no home: it holds a box in the tree only when nothing else does (I2).
void Index::tree() const {
  Indexed& indexed = model_.indexed_;
  if (!indexed.treeStale) return;
  indexed.parent.clear();
  indexed.children.clear();
  // what was read from the tree before is dropped with it: the intervals and the chains are numbered again when asked
  indexed.span.clear();
  indexed.holders.clear();
  indexed.byScope.clear();
  // Whether `id` is `start` or holds it. No walk needs a guard against a cycle: every link below enters only when this
  // says it closes none, so the links already in the tree hold none and every walk up them ends (DS-1236: the guard
  // was a set of strings built per link).
  const auto above = [&indexed](const std::string& start, const std::string& id) {
    if (start == id) return true;
    for (auto it = indexed.parent.find(start); it != indexed.parent.end(); it = indexed.parent.find(it->second))
      if (it->second == id) return true;
    return false;
  };
  // `held` under `holder`, unless something holds it already or the link would close a cycle
  const auto hold = [&indexed, &above](const std::string& holder, const std::string& held) {
    if (indexed.parent.count(held) || above(holder, held)) return;
    indexed.parent.emplace(held, holder);
    indexed.children[holder].push_back(held);
  };
  const auto contains = indexed.kind.find("contains");
  if (contains != indexed.kind.end()) {
    for (const std::size_t position : contains->second) {
      const Relation& r = model_.relations_[position];
      if (!r.capture) hold(r.from, r.to);
    }
  }
  for (const auto& pair : model_.entities_) {
    const Entity& e = pair.second;
    if (e.expected) continue;
    if (!e.scope.empty() && e.scope != e.id && !indexed.parent.count(e.id) && model_.find(e.scope)) hold(e.scope, e.id);
  }
  if (contains != indexed.kind.end()) {
    for (const std::size_t position : contains->second) {  // a box only captured, as one nobody declares: held where captured
      const Relation& r = model_.relations_[position];
      if (r.capture) hold(r.from, r.to);
    }
  }
  indexed.treeStale = false;
}

std::string Index::throughCapture(const std::string& path) const {
  const std::vector<std::string> found = throughCaptures(path);
  return found.size() == 1 ? found.front() : "";  // two captures of the name it goes through: it names neither
}

std::vector<std::string> Index::throughCaptures(const std::string& path) const {
  std::vector<std::string> found;
  throughCaptures(path, 0, found);
  return found;
}

void Index::throughCaptures(const std::string& path, int depth, std::vector<std::string>& found) const {
  if (depth > 64) return;  // captures that hold each other: a path through them ends somewhere
  for (std::size_t cut = path.find("::"); cut != std::string::npos; cut = path.find("::", cut + 2)) {
    const std::string container = path.substr(0, cut);
    if (!model_.find(container)) continue;
    const std::size_t next = path.find("::", cut + 2);
    const std::string name = path.substr(cut + 2, next == std::string::npos ? std::string::npos : next - cut - 2);
    const std::string rest = next == std::string::npos ? "" : path.substr(next);
    // every capture of the name: libdriftspec::render is ds::render and core::render when it captures both
    for (const Relation& r : fromOfKind(container, "contains")) {
      const Entity* held = r.capture ? model_.find(r.to) : nullptr;
      if (!held || held->name != name) continue;
      const std::string along = r.to + rest;
      if (model_.find(along)) {
        if (std::find(found.begin(), found.end(), along) == found.end()) found.push_back(along);
        continue;
      }
      throughCaptures(along, depth + 1, found);
    }
  }
}

std::string Index::parent(const std::string& id) const {
  tree();
  const auto found = model_.indexed_.parent.find(id);
  return found == model_.indexed_.parent.end() ? "" : found->second;
}

std::vector<std::string> Index::children(const std::string& id) const {
  tree();
  const auto found = model_.indexed_.children.find(id);
  return found == model_.indexed_.children.end() ? std::vector<std::string>{} : found->second;
}

std::vector<std::string> Index::childrenOfKind(const std::string& id, const std::string& kind) const {
  tree();
  std::vector<std::string> out;
  const auto found = model_.indexed_.children.find(id);
  if (found == model_.indexed_.children.end()) return out;
  for (const std::string& child : found->second) {
    const Entity* e = model_.find(child);
    if (e && model_.metamodel_->nameOf(e->kind) == kind) out.push_back(child);
  }
  return out;
}

// Every node of the tree numbered once, in pre-order from each top: entering a node, then its children in the order
// the tree holds them, then leaving it. A node's descendants are those entered after it and left no later. The tops
// come in no order: only how the intervals nest is read.
void Index::spans() const {
  tree();
  Indexed& indexed = model_.indexed_;
  if (!indexed.span.empty() || indexed.children.empty()) return;
  std::size_t clock = 0;
  std::vector<std::pair<const std::string*, std::size_t>> stack;  // a node and the next of its children to enter
  for (const auto& top : indexed.children) {
    if (indexed.parent.count(top.first)) continue;  // not a top: entered from what holds it
    indexed.span[top.first].first = clock++;
    stack.push_back({&top.first, 0});
    while (!stack.empty()) {
      auto& [node, next] = stack.back();
      const auto held = indexed.children.find(*node);
      if (held != indexed.children.end() && next < held->second.size()) {
        const std::string& child = held->second[next++];
        indexed.span[child].first = clock++;
        stack.push_back({&child, 0});
      } else {
        indexed.span[*node].second = clock++;
        stack.pop_back();
      }
    }
  }
}

bool Index::descends(const std::string& id, const std::string& ancestor) const {
  if (id == ancestor) return false;
  spans();
  const auto& span = model_.indexed_.span;
  const auto inner = span.find(id);
  const auto outer = span.find(ancestor);
  if (inner == span.end() || outer == span.end()) return false;
  return outer->second.first < inner->second.first && inner->second.second < outer->second.second;
}

const std::vector<std::string>& Index::holders(const std::string& id) const {
  tree();
  Indexed& indexed = model_.indexed_;
  const auto kept = indexed.holders.find(id);
  if (kept != indexed.holders.end()) return kept->second;
  std::vector<std::string> chain;
  for (auto up = indexed.parent.find(id); up != indexed.parent.end(); up = indexed.parent.find(up->second))
    chain.push_back(up->second);  // the tree has no cycle: every walk up ends
  return indexed.holders.emplace(id, std::move(chain)).first->second;
}

}  // namespace model
}  // namespace ds
}  // namespace drift
