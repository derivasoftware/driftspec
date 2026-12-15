#ifndef DRIFTSPEC_CHECK_FACTS_HPP
#define DRIFTSPEC_CHECK_FACTS_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "drift/core/facts/FactBase.hpp"
#include "drift/core/memory/Csr.hpp"
#include "drift/core/rules/Extension.hpp"
#include "drift/core/rules/Facts.hpp"
#include "drift/ds/check/KindFacts.hpp"
#include "drift/ds/check/RelationFacts.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// Where the facts a rule is evaluated over are read from (DS-1201 T3, until DS-1210): the model, or driftcore's facts.
enum class FactsSource { Model, Core };

/// The model as facts a rule is evaluated over (DS-380): the declared entities of each kind, every relation both ways,
/// the names a rule writes resolved to identities, and what each definition holds for. It is the one reader of the
/// model for the evaluator's pieces: the solver, the validator and the strata ask it, never the model. Only the
/// evaluator, which directs, writes into it: the constants the validator resolves and what the definitions derive.
/// Every string a binding of the solver points at lives here or among the solver's own texts (DS-381): storage the
/// evaluation owns and that does not move while it runs. What holds what is copied from the model's index once, so
/// nothing the solver binds points into the model, which the evaluator writes breaches and tables into.
///
/// Until DS-1210 it reads them from one of two sources (DS-1201 T3): its own index of the model, or driftcore's
/// rules::Facts over the fact base FactsExport fills from the model, by the words FactsExport lends. With the core,
/// every member below answers from the core's facts but what is the model's alone (the formulas, a kind of the
/// language, a place); what holds and what points into an unread spec are lent to them.
class Facts {
 public:
  /// The source a run reads: the core when DS_CHECK_FACTS is "core", else the model.
  static FactsSource fromEnvironment();

  Facts(const model::Model& model, const model::Metamodel& metamodel, FactsSource source = fromEnvironment())
      : model_(model), metamodel_(metamodel), source_(source) {}
  Facts(const Facts&) = delete;  // what it keeps is pointed into

  /// Reads the model's relations and declared entities into the joins a rule asks for, and copies what holds what
  /// from the model's index (DS-171), once: what the solver binds points into what it makes. Every name is kept once,
  /// the names sorted, so a name's place is its id and ids sort as the names do (CST-00710-1); a relation and what
  /// holds what are a Csr over ids, a kind a Bitset over ids, on driftcore's memory module.
  void index();

  /// The dense id of a name, by its place when it is one the facts keep, else by its text; none when they keep none.
  std::uint32_t idOf(const std::string* name) const;
  /// Where the facts keep a text; nullptr when they keep no such one.
  const std::string* placeOf(const std::string* name) const;
  /// Whether two names are the same: by place when the facts keep both, by text otherwise.
  bool same(const std::string* a, const std::string* b) const {
    if (core_) return core_->same(a, b);
    return a == b || (!(kept(a) && kept(b)) && *a == *b);
  }

  /// The index of a kind, by its name; -1 when no declared entity is of it.
  int kindIndex(const std::string& kind) const {
    if (core_) return core_->kindIndex(kind);
    const auto it = kindIndex_.find(kind);
    return it == kindIndex_.end() ? -1 : it->second;
  }
  /// The declared entities of a kind, by its index, in the order of their names; none for -1.
  const std::vector<const std::string*>& members(int kind) const {
    if (core_) return core_->members(kind);
    return kind < 0 ? noMembers_ : kinds_[static_cast<std::size_t>(kind)].members;
  }
  /// The declared entities of a kind, by its name, in the order of their names.
  const std::vector<const std::string*>& ofKind(const std::string& kind) const { return members(kindIndex(kind)); }
  /// The declared entities of a kind inside a scope, by contains (DS-268 kept), in ofKind's order and where the facts
  /// keep them, so a binding points where it did when it walked ofKind (DS-503). Built from contains on the first ask
  /// for that kind and scope and kept while the facts last: a scoped range, nested or not, walks only what its scope
  /// holds instead of every entity of its kind again for each binding of the ranges before it.
  const std::vector<const std::string*>& ofKindIn(const std::string& kind, const std::string& scope) const;
  /// The index of a relation, by its name; -1 when the model has none of it.
  int relationIndex(const std::string& relation) const {
    if (core_) return core_->relationIndex(relation);
    const auto it = relationIndex_.find(relation);
    return it == relationIndex_.end() ? -1 : it->second;
  }
  /// How many pairs a relation has, by its index; 0 for -1.
  std::size_t pairs(int relation) const {
    if (core_) return core_->pairs(relation);
    return relation < 0 ? 0 : relations_[static_cast<std::size_t>(relation)].forward.edges();
  }
  /// Each target of `from` by a relation, in the order the model states them, handed to `visit` until it returns false;
  /// whether it never did.
  template <class Visit>
  bool eachTarget(int relation, const std::string* from, Visit&& visit) const {
    if (core_) return core_->eachTarget(relation, from, std::forward<Visit>(visit));
    return relation < 0 || each(relations_[static_cast<std::size_t>(relation)].forward, from, visit);
  }
  /// Each entity a range covers, handed to `visit`: of its kind, or of each of its kinds in the order written (DS-1143),
  /// inside `scope` when it is not "", each kind's in ofKind's order.
  template <class Visit>
  void eachRanged(const drift::core::rules::Range& range, const std::string& scope, Visit&& visit) const {
    for (const std::string& kind : range.kinds)
      for (const std::string* entity : scope.empty() ? ofKind(kind) : ofKindIn(kind, scope)) visit(entity);
  }
  /// Each source that reaches `to` by a relation, in the order the model states them.
  template <class Visit>
  bool eachSource(int relation, const std::string* to, Visit&& visit) const {
    if (core_) return core_->eachSource(relation, to, std::forward<Visit>(visit));
    return relation < 0 || each(relations_[static_cast<std::size_t>(relation)].backward, to, visit);
  }
  /// Each pair of a relation, its sources in the order of their names, a source's targets in the order stated.
  template <class Visit>
  bool eachPair(int relation, Visit&& visit) const {
    if (core_) return core_->eachPair(relation, std::forward<Visit>(visit));
    if (relation < 0) return true;
    const drift::core::memory::Csr& forward = relations_[static_cast<std::size_t>(relation)].forward;
    for (std::uint32_t from = 0; from < forward.nodes(); ++from)
      for (const std::uint32_t to : forward.targets(from))
        if (!visit(&names_[from], &names_[to])) return false;
    return true;
  }

  /// Records what a name written in a formula resolves to (the evaluator records what the validator resolved).
  void record(const std::string& owner, const std::string& written, const std::string& identity) {
    if (core_) return core_->record(owner, written, identity);
    if (readers_) throw std::logic_error("the facts grow only between solves: a binding points into them");
    constants_[key(owner, written)] = keep(identity);
  }
  /// What a name written in a formula resolves to; false when it was never resolved.
  bool constant(const std::string& owner, const std::string& written, std::string& out_identity) const {
    if (core_) return core_->constant(owner, written, out_identity);
    const auto it = constants_.find(key(owner, written));
    if (it == constants_.end()) return false;
    out_identity = *it->second;
    return true;
  }
  /// What a name written in a formula resolves to, where the facts keep it; nullptr when it was never resolved.
  const std::string* constantOf(const std::string& owner, const std::string& written) const {
    if (core_) return core_->constantOf(owner, written);
    const auto it = constants_.find(key(owner, written));
    return it == constants_.end() ? nullptr : it->second;
  }
  /// The definition a formula applies by the name it writes; "" when it names none.
  std::string definitionOf(const std::string& owner, const std::string& name) const {
    std::string out;
    constant(owner, "call:" + name, out);
    return out;
  }
  /// What a definition holds for, as derived so far; nullptr when nothing is derived for it.
  const drift::core::rules::Extension* derived(const std::string& definition) const {
    if (core_) return core_->derived(definition);
    const auto it = extension_.find(definition);
    return it == extension_.end() ? nullptr : &it->second;
  }
  /// Adds a tuple a definition holds for, each name where the facts keep it; true when it is new (DS-770).
  bool derive(const std::string& definition, std::vector<const std::string*> tuple);
  /// Adds the tuples a solve kept, `count` rows of `arity` names one after another, as derive adds each: the definition
  /// looked up once, one buffer for every tuple (DS-885).
  void deriveRows(const std::string& definition, const std::string* const* rows, std::size_t count, std::size_t arity);
  /// A solve starts reading the facts, and ends; while one reads, the facts refuse to grow (DS-381).
  void reading() const {
    if (core_) return core_->reading();
    ++readers_;
  }
  void done() const {
    if (core_) return core_->done();
    --readers_;
  }

  /// Whether a name as a rule writes it points into a spec that was not read (REQ-00961-1).
  bool intoUnread(const std::string& written) const { return unread(written); }  // the domain's, never the core facts' (T4)
  /// The formulas of the model, by the identity of the rule, definition or table that writes each.
  const std::map<std::string, drift::core::rules::Formula>& formulas() const { return model_.formulas(); }
  /// Whether an entity is declared and of a kind of the language.
  bool kindIs(const std::string& id, model::Kind kind) const;
  /// The kind of an entity; false when the model holds none of that identity.
  bool kindOf(const std::string& id, model::Kind& out_kind) const;
  /// Whether an entity is declared (not expected) and of the kind a rule names.
  bool isOfKind(const std::string& id, const std::string& kind) const { return isOfKind(&id, kindIndex(kind)); }
  /// The same, the kind by its index: a bit, when the facts keep the name. It answers as the model stood when the
  /// facts were read.
  bool isOfKind(const std::string* id, int kind) const {
    if (core_) return core_->isOfKind(id, kind);
    if (kind < 0) return false;
    const std::uint32_t at = idOf(id);
    return at != kNone && kinds_[static_cast<std::size_t>(kind)].bits.test(at);
  }
  /// The scope an entity is declared in; "" when the model holds none of that identity.
  std::string scopeOf(const std::string& id) const;
  /// Where an entity is written; empty when the model holds none of that identity.
  drift::core::finding::Location locationOf(const std::string& id) const;
  /// A field of an entity: its name, its identity or a field it writes; "" when the model holds none.
  std::string fieldOf(const std::string& id, const std::string& field) const;
  /// Whether a text has the shape of an artefact's id: capitals, a number and a revision (REQ-00001-1).
  static bool idShaped(const std::string& text);
  /// Whether an entity is declared, and not only expected.
  bool declared(const std::string& id) const;
  /// Whether some entity of the model writes a field.
  bool written(const std::string& field) const;
  /// Whether some entity of the model writes this value in a field.
  bool written(const std::string& field, const std::string& value) const;
  /// Every field some entity of the model writes.
  std::set<std::string> writtenFields() const;
  /// What an entity is, as a rule reads it with name(x), id(x) or kind(x): its name, its identity or the name of its
  /// kind; "" when the model holds none of that identity (DS-403).
  std::string propertyOf(const std::string& id, const std::string& property) const;
  /// Whether an entity carries a flag, as `m is abstract` reads it (DS-403).
  bool flagged(const std::string& id, const std::string& flag) const;
  /// Keeps the pattern a formula matches against, compiled once by the validator (DS-403).
  void learn(const std::string& owner, const std::string& written, std::regex pattern) {
    if (core_) return core_->learn(owner, written, std::move(pattern));
    if (readers_) throw std::logic_error("the facts grow only between solves: a binding points into them");
    patterns_.insert_or_assign(key(owner, written), std::move(pattern));
  }
  /// The pattern a formula writes, as compiled; nullptr when it was never compiled.
  const std::regex* patternOf(const std::string& owner, const std::string& written) const {
    if (core_) return core_->patternOf(owner, written);
    const auto it = patterns_.find(key(owner, written));
    return it == patterns_.end() ? nullptr : &it->second;
  }
  /// Whether the model keeps a rule: it has no breach.
  bool holds(const std::string& rule) const;
  /// What holds an entity, by contains, where the facts keep it; nullptr at the top.
  const std::string* parentOf(const std::string* id) const {
    if (core_) return core_->parentOf(id);
    const std::uint32_t at = idOf(id);
    return at == kNone || parent_[at] == kNone ? nullptr : &names_[parent_[at]];
  }
  /// Each entity `id` holds, by contains, in the index's order, handed to `visit` until it returns false.
  template <class Visit>
  bool eachChild(const std::string* id, Visit&& visit) const {
    if (core_) return core_->eachChild(id, std::forward<Visit>(visit));
    return each(children_, id, visit);
  }
  /// The steps of walking what `id` holds at any depth, by contains: an estimate for the solver alone (what two boxes
  /// hold is a step from each, a loop ends the count early); 0 for a name the facts do not keep.
  std::uint32_t heldCount(const std::string* id) const {
    if (core_) return core_->heldCount(id);
    const std::uint32_t at = idOf(id);
    return at == kNone ? 0 : held_[at];
  }
  /// Whether `outer` holds `inner`, by contains, else by the box an artefact was written in (DS-268).
  bool contains(const std::string& outer, const std::string& inner) const;
  /// What a call passes, as the sequence writes it: each parameter of the operation it calls with the argument in
  /// its place, in order; empty when the call or what it calls is not in the model.
  std::vector<std::pair<std::string, std::string>> argsTo(const std::string& call) const;

 private:
  /// Each box that holds `inner`, as contains reads it, from the nearest out, handed to `visit` until it returns false
  /// (DS-941): the one walk contains and ofKindIn share.
  template <class Visit>
  void eachBoxAround(const std::string& inner, Visit&& visit) const;
  static constexpr std::uint32_t kNone = 0xFFFFFFFFu;  ///< no id
  /// The key of a name an owner writes.
  static std::string key(const std::string& owner, const std::string& written) { return owner + "\n" + written; }
  /// Whether a text is one of the names, by its place.
  bool kept(const std::string* name) const {
    const std::less<const std::string*> before;
    return !before(name, names_.data()) && before(name, names_.data() + names_.size());
  }
  /// Counts what each name holds at any depth, from the children (REQ-00717-1).
  void countHeld();
  /// What the model holds, lent to the core's facts as their callback; and what points into an unread spec.
  bool breachless(const std::string& rule) const;
  bool unread(const std::string& written) const { return model_.specs().namesUnread(written); }
  /// Fills the fact base from the model and reads it into the core's facts (DS-1201 T3).
  void indexCore();
  /// Where the facts keep a name: among the names, else among the ones the model does not hold, kept now when new.
  const std::string* keep(const std::string& name);
  /// Each name `at` reaches, until `visit` returns false; whether it never did.
  template <class Visit>
  bool each(const drift::core::memory::Csr& reached, const std::string* at, Visit& visit) const {
    const std::uint32_t from = idOf(at);
    if (from == kNone) return true;
    for (const std::uint32_t to : reached.targets(from))
      if (!visit(&names_[to])) return false;
    return true;
  }

  const model::Model& model_;
  const model::Metamodel& metamodel_;
  const FactsSource source_;
  std::unique_ptr<drift::core::facts::FactBase> base_;              ///< with the core: what FactsExport filled, sealed
  std::unique_ptr<drift::core::rules::Facts> core_;                 ///< with the core: its facts, read; null with the model
  std::vector<std::string> names_;                                  ///< every name, each once, sorted: a name's index is its id
  std::unordered_set<std::string> others_;                          ///< what a formula's names stand for that is no name; never moves
  std::vector<KindFacts> kinds_;                                    ///< by kind index
  std::unordered_map<std::string, int> kindIndex_;                  ///< by the kind's name
  std::vector<RelationFacts> relations_;                            ///< by relation index
  std::unordered_map<std::string, int> relationIndex_;              ///< by the relation's name
  std::vector<std::uint32_t> parent_;                               ///< by id: what holds it, copied from the index
  drift::core::memory::Csr children_;                               ///< by id: what it holds, in the index's order
  std::vector<std::uint32_t> held_;                                 ///< by id: how many it holds at any depth
  std::vector<const std::string*> noMembers_;                       ///< the members of a kind nothing is of
  std::map<std::string, const std::string*> constants_;             ///< owner and name as written, to identity
  std::map<std::string, std::regex> patterns_;                      ///< owner and pattern as written, compiled
  std::map<std::string, drift::core::rules::Extension> extension_;  ///< what each definition holds for
  /// kind, then box, to the entities of that kind the box holds (DS-503), every box of a kind built in one walk of it on
  /// the first ask (DS-941); a new entry never moves the others
  mutable std::map<std::string, std::map<std::string, std::vector<const std::string*>>> inBox_;
  mutable std::size_t readers_ = 0;  ///< solves reading now
  bool read_ = false;                ///< whether index() has read the model (CST-00716-1)
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_FACTS_HPP
