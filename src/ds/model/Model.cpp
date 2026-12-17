#include "drift/ds/model/Model.hpp"

#include <algorithm>
#include <charconv>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <system_error>
#include <tuple>
#include <utility>

#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace model {

bool Param::operator==(const Param& other) const {
  return std::tie(name, type, defaultValue) == std::tie(other.name, other.type, other.defaultValue);
}

bool WrittenTransition::operator==(const WrittenTransition& other) const {
  return std::tie(from, to, event, guard, action) == std::tie(other.from, other.to, other.event, other.guard, other.action) &&
         std::tie(location.file, location.line, location.column, location.endLine, location.endColumn) ==
             std::tie(other.location.file, other.location.line, other.location.column, other.location.endLine, other.location.endColumn);
}

bool RuleLiteral::operator==(const RuleLiteral& other) const {
  return std::tie(negated, left, op, right) == std::tie(other.negated, other.left, other.op, other.right);
}

bool WrittenRule::operator==(const WrittenRule& other) const {
  return state == other.state && literals == other.literals &&
         std::tie(location.file, location.line, location.column, location.endLine, location.endColumn) ==
             std::tie(other.location.file, other.location.line, other.location.column, other.location.endLine, other.location.endColumn);
}

bool Entity::operator==(const Entity& other) const {
  return std::tie(kind, id, name, scope, fields, flags, params, args, transitions, rules, expected) ==
             std::tie(other.kind, other.id, other.name, other.scope, other.fields, other.flags, other.params, other.args, other.transitions,
                      other.rules, other.expected) &&
         std::tie(location.file, location.line, location.column, location.endLine, location.endColumn) ==
             std::tie(other.location.file, other.location.line, other.location.column, other.location.endLine, other.location.endColumn);
}

bool Entity::has(const std::string& flag) const {
  for (const auto& f : flags) {
    if (f == flag) return true;
  }
  return false;
}

int Entity::required() const {
  return static_cast<int>(std::count_if(params.begin(), params.end(), [](const Param& p) { return p.defaultValue.empty(); }));
}

bool Entity::takes(int argc) const { return argc >= required() && argc <= static_cast<int>(params.size()); }

const std::string& Entity::field(const std::string& key) const {
  static const std::string kNone;  // no copy for a field read, written or not (DS-345)
  const auto found = fields.find(key);
  return found == fields.end() ? kNone : found->second;
}

bool Entity::number(const std::string& key, int& out_number) const {
  const std::string& written = field(key);
  if (written.empty() || written.find_first_not_of("0123456789") != std::string::npos) return false;
  int read = 0;  // from_chars says when the digits overflow an int, where std::stoi threw (DS-337)
  if (std::from_chars(written.data(), written.data() + written.size(), read).ec != std::errc()) return false;
  out_number = read;
  return true;
}

// A member written with a behaviour's name takes the identity of the behaviour when the behaviour exists (DS-222).
bool Model::behaviour(Kind kind) { return kind == Kind::Sequence || kind == Kind::State; }

const Entity& Model::declare(Entity entity) {
  derived_.forget();  // what readers derived read the model as it was (DS-926)
  Entity* kept = lookup_.find(entities_, entity.id);
  if (!kept) {
    indexEntity(entity, true);
    std::string id = entity.id;
    auto entered = entities_.emplace(std::move(id), std::move(entity)).first;  // handed over, not copied (DS-726)
    lookup_.entered(entities_, entered->first, entered->second);
    return entered->second;
  }
  Entity& existing = *kept;
  if (existing.expected && !entity.expected) {
    // a declaration arrives for something referenced earlier (R6)
    indexed_.treeStale = true;
    indexed_.declared.replace(existing, entity);
    existing = std::move(entity);
    return existing;
  }
  if (entity.expected) {
    return existing;  // a second reference to the same expected node
  }
  // a behaviour and a member named after it: said once, on the member, and the behaviour keeps the identity, so
  // what is written about it (its jumps, its diagram) is still read as it was meant (DS-222)
  if (behaviour(entity.kind) != behaviour(existing.kind)) {
    const Entity& member = behaviour(entity.kind) ? existing : entity;
    report(metamodel_->finding(Code::E_NAME_RESERVED,
                               metamodel_->nameOf(member.kind) + " " + Identity(member.id).diagramName() + " takes the identity of the " +
                                   ((behaviour(entity.kind) ? entity.kind : existing.kind) == Kind::State ? "state machine" : "sequence") +
                                   " written for what holds it: rename the " + metamodel_->nameOf(member.kind),
                               member.location, member.id));
    if (behaviour(entity.kind)) {
      indexEntity(existing, false);
      existing = entity;
      indexEntity(existing, true);
    }
    return existing;
  }
  // a package or a module reopens only one of its own kind: a box of another kind of the same name is a second
  // declaration, not more of the first (DS-615, audit SIN-05: a module merged into an interface lost its kind)
  const bool reopenable = (entity.kind == Kind::Package || entity.kind == Kind::Module) && existing.kind == entity.kind;
  if (!reopenable) {
    reportDuplicate(entity, entity.id, existing);
    return existing;
  }
  // a box reopened in several files is where the declaration that says something of it is (its fields), else the
  // first by path: which file is read first no longer decides it on its own (DS-349)
  if (existing.fields.empty() && !entity.fields.empty()) {
    existing.location = entity.location;
    // what holds it holds it where it is: the containment moves with it
    const auto name = names_->find(existing.id);
    if (name != Names::kNone)
      for (std::uint32_t at = indexed_.to.first(name); at != RelationChains::kEnd; at = indexed_.to.after(at))
        if (relations_[at].kind == "contains") relations_[at].location = entity.location;
  }
  return existing;
}

std::string Model::articled(const std::string& word) {
  return (word.empty() || std::string("aeiou").find(word[0]) == std::string::npos ? "a " : "an ") + word;
}

void Model::reportDuplicate(const Entity& entity, const std::string& id, const Entity& first) {
  report(metamodel_->finding(Code::E_DUPLICATE_IDENTITY,
                             metamodel_->nameOf(entity.kind) + " " + Identity(id).diagramName() + " is declared twice (first at " +
                                 first.location.file + ":" + std::to_string(first.location.line) +
                                 (first.kind == entity.kind ? "" : ", as " + articled(metamodel_->nameOf(first.kind))) + ")",
                             entity.location, id));
}

const Entity* Model::find(std::string_view id) const {
  // the lookup is the const model's own cache of where its entities are: asking it changes no entity (DS-703)
  return lookup_.find(const_cast<std::map<std::string, Entity>&>(entities_), id);
}

Entity& Model::held(const std::string& id) {
  Entity* kept = lookup_.find(entities_, id);
  // a writer names what it declared or found: an identity the model does not keep is a defect of ds
  if (!kept) throw std::logic_error("the model keeps no entity '" + id + "' to change");
  return *kept;
}

void Model::annotate(const std::string& id, const std::string& key, const std::string& value) {
  derived_.forget();
  held(id).fields[key] = value;
}

void Model::unannotate(const std::string& id, const std::string& key) {
  derived_.forget();
  held(id).fields.erase(key);
}

void Model::addUp(const std::string& id, const std::string& key, const std::string& value) {
  const std::string kept = held(id).field(key);
  if (kept.empty())
    annotate(id, key, value);
  else if (kept != value && (", " + kept + ",").find(", " + value + ",") == std::string::npos)
    annotate(id, key, kept + ", " + value);
}

void Model::refine(const Entity& later) {
  derived_.forget();
  Entity& kept = held(later.id);
  for (const auto& f : later.fields) kept.fields[f.first] = f.second;
  kept.flags.insert(kept.flags.end(), later.flags.begin(), later.flags.end());
  if (!later.params.empty()) kept.params = later.params;
  kept.location = later.location;
}

void Model::relate(Relation relation) {
  derived_.forget();
  // a relation the metamodel does not declare is a defect of ds, not of the specification read
  if (!metamodel_->relationOf(relation.kind)) throw std::logic_error("the metamodel does not declare the relation '" + relation.kind + "'");
  // the index numbers a relation's place in 32 bits, its last value meaning none (DS-1256)
  if (relations_.size() >= RelationChains::kEnd) throw std::length_error("more relations than the model's index can number");
  ++relationsMoved_;                          // the vector may grow into new memory: a range made before reads what moved (DS-1258)
  relations_.push_back(std::move(relation));  // handed over, not copied (DS-726)
  const Relation& kept = relations_.back();
  link(kept, static_cast<std::uint32_t>(relations_.size() - 1));
  if (kept.kind == "contains") indexed_.treeStale = true;
}

void Model::link(const Relation& relation, std::uint32_t position) {
  // each end and the kind named once, interned; the position joins each one's list (DS-1256)
  // each end and the kind by its id in the model's names, which hold them already (DS-1322)
  indexed_.from.link(names_->intern(relation.from), position);
  indexed_.to.link(names_->intern(relation.to), position);
  indexed_.kind.link(names_->intern(relation.kind), position);
}

void Model::indexEntity(const Entity& entity, bool enters) {
  indexed_.treeStale = true;
  if (enters)
    indexed_.declared.enter(entity);
  else
    indexed_.declared.leave(entity);
}

void Model::indexAgain() {
  ++relationsMoved_;
  indexed_ = Indexed();
  for (const auto& pair : entities_) indexEntity(pair.second, true);
  for (std::size_t position = 0; position < relations_.size(); ++position) link(relations_[position], static_cast<std::uint32_t>(position));
}

bool Model::rename(const std::string& from, const std::string& to) {
  derived_.forget();
  if (from == to) return true;
  auto it = entities_.find(from);
  if (it == entities_.end()) return false;
  if (const Entity* other = find(to); other && !other->expected) {
    reportDuplicate(it->second, to, *other);
    return false;
  }
  lookup_.forget();     // identities move: the lookup is built again at the next question (DS-703)
  entities_.erase(to);  // an expected node gives way to the declaration
  // each entity moves as it is, its node taken out and put back under its new identity: nothing is copied
  auto moved = entities_.extract(it);
  moved.key() = to;
  moved.mapped().id = to;
  entities_.insert(std::move(moved));
  const Identity outer(from);
  // members: everything whose identity or scope begins with the old one
  std::vector<decltype(entities_)::node_type> members;
  for (auto m = entities_.begin(); m != entities_.end();) {
    if (m->first != from && Identity(m->first).within(outer)) {  // a member or a scenario of what is renamed
      auto member = entities_.extract(m++);
      Entity& e = member.mapped();
      e.id = to + member.key().substr(from.size());
      if (e.scope.rfind(from, 0) == 0) e.scope = to + e.scope.substr(from.size());
      member.key() = e.id;
      members.push_back(std::move(member));
    } else {
      if (m->second.scope == from) m->second.scope = to;
      ++m;
    }
  }
  for (auto& member : members) entities_.insert(std::move(member));  // an identity already held keeps its entity
  auto translate = [&](std::string& id) {
    if (id == from)
      id = to;
    else if (Identity(id).within(outer))
      id = to + id.substr(from.size());
  };
  // what a rule of a renamed class says moves with it
  std::map<std::string, drift::core::rules::Formula> formulas;
  for (auto& f : formulas_) {
    std::string id = f.first;
    translate(id);
    formulas.emplace(id, f.second);
  }
  formulas_.swap(formulas);
  for (Relation& r : relations_) {
    translate(r.from);
    translate(r.to);
  }
  // a field that holds an identity moves with it: the metamodel says which (DS-346)
  const std::vector<std::string>& identities = metamodel_->identityFields();
  for (auto& e : entities_) {
    for (const std::string& key : identities) {
      const auto field = e.second.fields.find(key);
      if (field != e.second.fields.end()) translate(field->second);
    }
  }
  indexAgain();  // identities moved: what was indexed by the old ones is built again
  return true;
}

std::shared_ptr<const void> Model::derived(const std::string& key) const { return derived_.find(key); }

void Model::keep(const std::string& key, std::shared_ptr<const void> value) const { derived_.keep(key, std::move(value)); }

void Model::report(const drift::core::finding::Finding& finding) { findings_.push_back(finding); }

void Model::cover() {
  // what is not yet written is no finding (Owner, 2026-11-15; DS-216): it is kept apart, as coverage
  std::vector<drift::core::finding::Finding> findings;
  for (drift::core::finding::Finding& f : findings_) {
    if (metamodel_->severityOf(f.severity).keptApart) {  // born with the severity the catalogue gives its code (DS-379)
      coverage_.push_back(std::move(f));
    } else {
      findings.push_back(std::move(f));
    }
  }
  findings_.swap(findings);
}

void Model::withdrawEchoes(const std::set<std::string>& broken) {
  if (broken.empty()) return;
  findings_.erase(std::remove_if(findings_.begin(), findings_.end(),
                                 [&](const drift::core::finding::Finding& f) {
                                   // what says a file is broken stays: it does not parse, or it is not UTF-8 (DS-411)
                                   return f.code != "E-SYNTAX" && f.code != "E-ENCODING" &&
                                          (broken.count(f.location.file) || f.code == "W-REF-UNDECLARED");
                                 }),
                  findings_.end());
}

void Model::orderRelations() {
  // the files are read in the order of their paths: a relation's place followed it, so a renamed file moved edges in a
  // drawing and lines in an export. By source; a package or a module reopens in several files, so what leaves it is
  // ordered by where it goes too; any other source is written in one place and keeps the order it states (the steps of
  // a sequence, the members of a class) (DS-349)
  std::set<std::string_view> boxes;  // what reopens: read once, not once a comparison
  for (const auto& pair : entities_)
    if (pair.second.kind == Kind::Package || pair.second.kind == Kind::Module) boxes.insert(pair.first);
  const auto reopens = [&boxes](const std::string& id) { return boxes.count(id) > 0; };
  const auto before = [&reopens](const Relation& a, const Relation& b) {
    if (a.from != b.from) return a.from < b.from;
    if (!reopens(a.from)) return false;
    if (a.to != b.to) return a.to < b.to;
    return a.kind < b.kind;
  };
  // the positions are sorted, then the relations moved once into their places: the index learns where each went
  // instead of being built again from nothing (DS-1234)
  std::vector<std::size_t> order(relations_.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return before(relations_[a], relations_[b]); });
  std::vector<Relation> ordered;
  ordered.reserve(relations_.size());
  for (const std::size_t was : order) ordered.push_back(std::move(relations_[was]));
  relations_.swap(ordered);
  indexMoved();
}

void Model::indexMoved() {
  ++relationsMoved_;
  // each list linked again in the new order, one pass; the names stay, and the entities, which did not move (DS-1256)
  indexed_.from.clear();
  indexed_.to.clear();
  indexed_.kind.clear();
  for (std::size_t position = 0; position < relations_.size(); ++position) link(relations_[position], static_cast<std::uint32_t>(position));
  indexed_.treeStale = true;  // what holds what follows the contains in their new order
}

void Model::sortFindings() {
  // where it is written, then what it says: two findings on one line keep no order of the steps that found them (DS-382)
  const auto before = [](const drift::core::finding::Finding& a, const drift::core::finding::Finding& b) {
    if (a.location.file != b.location.file) return a.location.file < b.location.file;
    if (a.location.line != b.location.line) return a.location.line < b.location.line;
    if (a.code != b.code) return a.code < b.code;
    return a.message < b.message;
  };
  std::stable_sort(findings_.begin(), findings_.end(), before);
  std::stable_sort(coverage_.begin(), coverage_.end(), before);
}

}  // namespace model
}  // namespace ds
}  // namespace drift
