#include "drift/ds/check/Facts.hpp"

#include <algorithm>
#include <cstdlib>
#include <regex>
#include <string_view>

#include "drift/core/memory/Column.hpp"
#include "drift/core/rules/FactsCallbacks.hpp"
#include "drift/ds/export/FactsExport.hpp"

namespace drift {
namespace ds {
namespace check {

// What holds what (contains, else the declared scope), the entities of each kind and every relation
// both ways: the facts a rule is evaluated over.
// The joins a rule asks for: its relations by their ends, and the declared entities of each kind.
// What holds what is the model's own index (DS-171).
FactsSource Facts::fromEnvironment() {
  const char* chosen = std::getenv("DS_CHECK_FACTS");
  return chosen && std::string(chosen) == "core" ? FactsSource::Core : FactsSource::Model;
}

void Facts::index() {
  if (read_) throw std::logic_error("the facts are read once: a binding points into them");
  read_ = true;
  if (source_ == FactsSource::Core) return indexCore();
  // the relations are walked where the model keeps them, never copied (DS-885, CST-00030-1): each walk below
  // keeps only what it copies itself
  // what holds what, as the index answers it: every entity and every end a `contains` reaches may have a holder
  const model::Index index = model_.index();
  std::vector<std::pair<std::string, std::string>> parents;   // (what is held, its holder)
  std::vector<std::pair<std::string, std::string>> children;  // (holder, what it holds), in the index's order
  std::unordered_set<std::string> asked;                      // the ends no entity declares: an entity is asked once, as it is listed
  std::unordered_set<std::string> holders;
  const auto copy = [&](const std::string& id) {
    std::string up = index.parent(id);
    if (up.empty()) return;
    if (holders.insert(up).second)
      for (auto& child : index.children(up)) children.emplace_back(up, std::move(child));
    parents.emplace_back(id, std::move(up));
  };
  for (const auto& pair : model_.entities()) copy(pair.first);
  index.visitAll([&](const model::Relation& r) {
    if (r.kind != "contains") return;
    const model::Entity* listed = model_.find(r.to);  // listed under that very id: asked already (find also reads stems)
    if ((!listed || listed->id != r.to) && asked.insert(r.to).second) copy(r.to);
  });
  // Every name once, sorted (CST-00710-1). The model lists its entities by identity already, so they are the names as
  // they come; only a relation's end or a holder no entity declares has them gathered and sorted (REQ-00713-1).
  for (const auto& pair : model_.entities()) names_.push_back(pair.first);
  std::unordered_map<std::string_view, std::uint32_t> ids;
  const auto number = [&] {
    ids.clear();
    ids.reserve(names_.size());
    for (std::uint32_t i = 0; i < names_.size(); ++i) ids.emplace(names_[i], i);
  };
  number();
  std::vector<std::string> undeclared;
  const auto meet = [&](const std::string& name) {
    if (!ids.count(name)) undeclared.push_back(name);
  };
  index.visitAll([&](const model::Relation& r) { meet(r.from), meet(r.to); });
  for (const auto& p : parents) meet(p.first), meet(p.second);
  for (const auto& c : children) meet(c.second);
  if (!undeclared.empty()) {
    names_.insert(names_.end(), undeclared.begin(), undeclared.end());
    std::sort(names_.begin(), names_.end());
    names_.erase(std::unique(names_.begin(), names_.end()), names_.end());
    number();
  }
  const auto n = static_cast<std::uint32_t>(names_.size());
  for (const auto& pair : model_.entities()) {
    const model::Entity& e = pair.second;
    if (e.expected) continue;
    const auto kind = kindIndex_.emplace(metamodel_.nameOf(e.kind), static_cast<int>(kinds_.size()));
    if (kind.second) {
      kinds_.emplace_back();
      kinds_.back().bits.resize(n);
    }
    KindFacts& of = kinds_[static_cast<std::size_t>(kind.first->second)];
    const std::uint32_t id = ids.at(pair.first);
    of.members.push_back(&names_[id]);
    of.bits.set(id);
  }
  using Ids = drift::core::memory::Column<std::uint32_t>;
  std::vector<std::pair<Ids, Ids>> ends;  // by relation index: the sources and the targets, as stated
  index.visitAll([&](const model::Relation& r) {
    const auto relation = relationIndex_.emplace(r.kind, static_cast<int>(ends.size()));
    if (relation.second) ends.emplace_back();
    auto& of = ends[static_cast<std::size_t>(relation.first->second)];
    of.first.push(ids.at(r.from));
    of.second.push(ids.at(r.to));
  });
  relations_.resize(ends.size());
  for (std::size_t r = 0; r < ends.size(); ++r) {
    relations_[r].forward.build(n, ends[r].first, ends[r].second);
    relations_[r].backward.build(n, ends[r].second, ends[r].first);
  }
  parent_.assign(n, kNone);
  for (const auto& p : parents) parent_[ids.at(p.first)] = ids.at(p.second);
  Ids from;
  Ids to;
  for (const auto& c : children) {
    from.push(ids.at(c.first));
    to.push(ids.at(c.second));
  }
  children_.build(n, from, to);
  countHeld();
}

// The core's facts over the fact base FactsExport fills from the model, by the words it lends (DS-1201 T3): what holds
// is the model's, lent to them.
void Facts::indexCore() {
  base_ = std::make_unique<drift::core::facts::FactBase>();
  exporter::FactsExport(metamodel_).fill(model_, {}, *base_);
  core_ = std::make_unique<drift::core::rules::Facts>(*base_, exporter::FactsExport::words());
  drift::core::rules::FactsCallbacks callbacks;
  callbacks.holds = [this](const std::string& rule) { return breachless(rule); };
  core_->callbacks(std::move(callbacks));
  core_->index();
}

void Facts::countHeld() {
  const std::uint32_t n = children_.nodes();
  held_.assign(n, 0);
  std::vector<bool> met(n, false);
  std::vector<std::pair<std::uint32_t, bool>> stack;  // an id, and whether all it holds is counted
  for (std::uint32_t start = 0; start < n; ++start) {
    if (!met[start]) stack.emplace_back(start, false);
    while (!stack.empty()) {
      const auto [at, counted] = stack.back();
      stack.pop_back();
      if (counted) {
        std::uint64_t held = 0;
        for (const std::uint32_t child : children_.targets(at)) held += std::uint64_t{1} + held_[child];
        held_[at] = static_cast<std::uint32_t>(std::min<std::uint64_t>(held, kNone));  // an estimate: it stops, never wraps
      } else if (!met[at]) {
        met[at] = true;
        stack.emplace_back(at, true);
        for (const std::uint32_t child : children_.targets(at))
          if (!met[child]) stack.emplace_back(child, false);
      }
    }
  }
}

std::uint32_t Facts::idOf(const std::string* name) const {
  if (core_) return core_->idOf(name);
  if (kept(name)) return static_cast<std::uint32_t>(name - names_.data());
  const auto at = std::lower_bound(names_.begin(), names_.end(), *name);
  return at != names_.end() && *at == *name ? static_cast<std::uint32_t>(at - names_.begin()) : kNone;
}

const std::string* Facts::placeOf(const std::string* name) const {
  if (core_) return core_->placeOf(name);
  const std::uint32_t id = idOf(name);
  if (id != kNone) return &names_[id];
  const auto other = others_.find(*name);
  return other == others_.end() ? nullptr : &*other;
}

const std::string* Facts::keep(const std::string& name) {
  const std::uint32_t id = idOf(&name);
  return id == kNone ? &*others_.insert(name).first : &names_[id];
}

bool Facts::derive(const std::string& definition, std::vector<const std::string*> tuple) {
  if (core_) return core_->derive(definition, std::move(tuple));
  if (readers_) throw std::logic_error("the facts grow only between solves: a binding points into them");
  for (const std::string*& name : tuple)
    if (!kept(name)) name = keep(*name);
  return extension_.try_emplace(definition, names_).first->second.insert(tuple);
}

void Facts::deriveRows(const std::string& definition, const std::string* const* rows, std::size_t count, std::size_t arity) {
  if (core_) return core_->deriveRows(definition, rows, count, arity);
  if (count == 0) return;
  if (readers_) throw std::logic_error("the facts grow only between solves: a binding points into them");
  drift::core::rules::Extension& extension = extension_.try_emplace(definition, names_).first->second;
  std::vector<const std::string*> tuple;
  for (std::size_t k = 0; k < count; ++k) {
    tuple.assign(rows + k * arity, rows + (k + 1) * arity);
    for (const std::string*& name : tuple)
      if (!kept(name)) name = keep(*name);
    extension.insert(tuple);
  }
}

bool Facts::kindIs(const std::string& id, model::Kind kind) const {
  const model::Entity* e = model_.find(id);
  return e && e->kind == kind;
}

bool Facts::kindOf(const std::string& id, model::Kind& out_kind) const {
  const model::Entity* e = model_.find(id);
  if (!e) return false;
  out_kind = e->kind;
  return true;
}

std::string Facts::scopeOf(const std::string& id) const {
  if (core_) return core_->scopeOf(id);
  const model::Entity* e = model_.find(id);
  return e ? e->scope : "";
}

drift::core::finding::Location Facts::locationOf(const std::string& id) const {
  const model::Entity* e = model_.find(id);
  return e ? e->location : drift::core::finding::Location{};
}

std::string Facts::fieldOf(const std::string& id, const std::string& field) const {
  if (core_) return core_->fieldOf(id, field);
  const model::Entity* e = model_.find(id);
  return !e ? "" : field == "name" ? e->name : field == "id" ? e->id : e->field(field);
}

bool Facts::idShaped(const std::string& text) {
  static const std::regex kId("[A-Z]+-[0-9]+-[0-9]+");
  return std::regex_match(text, kId);
}

bool Facts::declared(const std::string& id) const {
  if (core_) return core_->declared(id);
  const model::Entity* e = model_.find(id);
  return e && !e->expected;
}

bool Facts::written(const std::string& field) const {
  if (core_) return core_->written(field);
  return std::any_of(model_.entities().begin(), model_.entities().end(),
                     [&field](const auto& e) { return e.second.fields.count(field) > 0; });
}

std::set<std::string> Facts::writtenFields() const {
  if (core_) return core_->writtenFields();
  std::set<std::string> out;
  for (const auto& e : model_.entities())
    for (const auto& f : e.second.fields) out.insert(f.first);
  return out;
}

bool Facts::written(const std::string& field, const std::string& value) const {
  if (core_) return core_->written(field, value);
  return std::any_of(model_.entities().begin(), model_.entities().end(), [&](const auto& e) {
    const auto found = e.second.fields.find(field);
    return found != e.second.fields.end() && found->second == value;
  });
}

std::string Facts::propertyOf(const std::string& id, const std::string& property) const {
  if (core_) return core_->propertyOf(id, property);
  const model::Entity* e = model_.find(id);
  if (!e) return "";
  if (property == "kind") return metamodel_.nameOf(e->kind);
  return property == "name" ? e->name : e->id;
}

bool Facts::flagged(const std::string& id, const std::string& flag) const {
  if (core_) return core_->flagged(id, flag);
  const model::Entity* e = model_.find(id);
  return e && e->has(flag);
}

bool Facts::holds(const std::string& rule) const { return core_ ? core_->holds(rule) : breachless(rule); }

bool Facts::breachless(const std::string& rule) const {
  const auto broken = model_.breaches().find(rule);
  return broken == model_.breaches().end() || broken->second.empty();
}

template <class Visit>
void Facts::eachBoxAround(const std::string& inner, Visit&& visit) const {
  const std::string* up = parentOf(&inner);
  if (!up) {  // an artefact hangs from no box by `contains`: it is in the box it was written in (DS-268)
    const model::Entity* e = model_.find(inner);
    std::string box = e ? e->scope : "";
    while (!box.empty() && (box.back() == '@' || box.back() == ':')) box.pop_back();
    if (box.empty() || !visit(box)) return;
    up = parentOf(&box);
  }
  for (; up; up = parentOf(up))
    if (!visit(*up)) return;
}

const std::vector<const std::string*>& Facts::ofKindIn(const std::string& kind, const std::string& scope) const {
  if (core_) return core_->ofKindIn(kind, scope);
  static const std::vector<const std::string*> none;
  auto boxes = inBox_.find(kind);
  if (boxes == inBox_.end()) {
    // every box of the kind in one walk: each entity joins each box around it, in ofKind's order, and not one walk of
    // the kind for each box asked (DS-941)
    boxes = inBox_.emplace(kind, std::map<std::string, std::vector<const std::string*>>()).first;
    for (const std::string* entity : ofKind(kind))
      eachBoxAround(*entity, [&](const std::string& box) {
        boxes->second[box].push_back(entity);
        return true;
      });
  }
  const auto found = boxes->second.find(scope);
  return found == boxes->second.end() ? none : found->second;
}

bool Facts::contains(const std::string& outer, const std::string& inner) const {
  if (core_) return core_->contains(outer, inner);
  bool found = false;
  eachBoxAround(inner, [&](const std::string& box) { return !(found = box == outer); });
  return found;
}

std::vector<std::pair<std::string, std::string>> Facts::argsTo(const std::string& call) const {
  if (core_) return core_->argsTo(call);
  std::vector<std::pair<std::string, std::string>> out;
  const std::string* target = nullptr;
  eachTarget(relationIndex("calls"), &call, [&target](const std::string* to) {
    target = to;  // the first it calls
    return false;
  });
  const model::Entity* message = target ? model_.find(call) : nullptr;
  if (!message) return out;
  const model::Entity* op = model_.find(*target);
  if (!op) return out;
  for (std::size_t i = 0; i < op->params.size() && i < message->args.size(); ++i) out.push_back({op->params[i].name, message->args[i]});
  return out;
}

}  // namespace check
}  // namespace ds
}  // namespace drift
