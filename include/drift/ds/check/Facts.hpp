#ifndef DRIFTSPEC_CHECK_FACTS_HPP
#define DRIFTSPEC_CHECK_FACTS_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/facts/FactBase.hpp"
#include "drift/core/finding/Location.hpp"
#include "drift/core/rules/Extension.hpp"
#include "drift/core/rules/Facts.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// The model as facts a rule is evaluated over (DS-380): the declared entities of each kind, every relation both ways,
/// the names a rule writes resolved to identities, and what each definition holds for. It is the one reader of the
/// model for the evaluator's pieces: the solver, the validator and the strata ask it, never the model. Only the
/// evaluator, which directs, writes into it: the constants the validator resolves and what the definitions derive.
///
/// They are driftcore's rules facts (DS-1201, DS-1210): FactsExport fills a fact base from the model, by the words it
/// lends, and the core's facts read it once; every string a binding of the solver points at lives there or among the
/// solver's own texts (DS-381), so nothing the solver binds points into the model, which the evaluator writes breaches
/// and tables into. What is the model's alone is answered from it: the formulas, a kind of the language, the place an
/// entity is written and whether a name points into a spec that was not read. Whether a rule holds is lent to the
/// core's facts.
class Facts {
 public:
  Facts(const model::Model& model, const model::Metamodel& metamodel) : model_(model), metamodel_(metamodel) {}
  Facts(const Facts&) = delete;  // what it keeps is pointed into

  /// Fills the fact base from the model and reads it into the core's facts, once (CST-00716-1): what the solver binds
  /// points into what they make. Every name is kept once, sorted, so a name's place is its id (CST-00710-1).
  void index();

  /// The dense id of a name, by its place when it is one the facts keep, else by its text; none when they keep none.
  std::uint32_t idOf(const std::string* name) const { return core().idOf(name); }
  /// Where the facts keep a text; nullptr when they keep no such one.
  const std::string* placeOf(const std::string* name) const { return core().placeOf(name); }
  /// Whether two names are the same: by place when the facts keep both, by text otherwise.
  bool same(const std::string* a, const std::string* b) const { return core().same(a, b); }

  /// The index of a kind, by its name; -1 when no declared entity is of it.
  int kindIndex(const std::string& kind) const { return core().kindIndex(kind); }
  /// The declared entities of a kind, by its index, in the order of their names; none for -1.
  const std::vector<const std::string*>& members(int kind) const { return core().members(kind); }
  /// The declared entities of a kind, by its name, in the order of their names.
  const std::vector<const std::string*>& ofKind(const std::string& kind) const { return core().ofKind(kind); }
  /// The declared entities of a kind inside a scope, by contains (DS-268 kept), in ofKind's order and where the facts
  /// keep them, so a binding points where it did when it walked ofKind (DS-503).
  const std::vector<const std::string*>& ofKindIn(const std::string& kind, const std::string& scope) const {
    return core().ofKindIn(kind, scope);
  }
  /// The index of a relation, by its name; -1 when the model has none of it.
  int relationIndex(const std::string& relation) const { return core().relationIndex(relation); }
  /// How many pairs a relation has, by its index; 0 for -1.
  std::size_t pairs(int relation) const { return core().pairs(relation); }
  /// Each target of `from` by a relation, in the order the model states them, handed to `visit` until it returns false;
  /// whether it never did.
  template <class Visit>
  bool eachTarget(int relation, const std::string* from, Visit&& visit) const {
    return core().eachTarget(relation, from, std::forward<Visit>(visit));
  }
  /// Each entity a range covers, handed to `visit`: of each of its kinds in the order written (DS-1143), inside
  /// `scope` when it is not "", each kind's in ofKind's order.
  template <class Visit>
  void eachRanged(const drift::core::rules::Range& range, const std::string& scope, Visit&& visit) const {
    for (const std::string& kind : range.kinds)
      for (const std::string* entity : scope.empty() ? ofKind(kind) : ofKindIn(kind, scope)) visit(entity);
  }
  /// Each source that reaches `to` by a relation, in the order the model states them.
  template <class Visit>
  bool eachSource(int relation, const std::string* to, Visit&& visit) const {
    return core().eachSource(relation, to, std::forward<Visit>(visit));
  }
  /// Each pair of a relation, its sources in the order of their names, a source's targets in the order stated.
  template <class Visit>
  bool eachPair(int relation, Visit&& visit) const {
    return core().eachPair(relation, std::forward<Visit>(visit));
  }

  /// Records what a name written in a formula resolves to (the evaluator records what the validator resolved).
  void record(const std::string& owner, const std::string& written, const std::string& identity) {
    core().record(owner, written, identity);
  }
  /// What a name written in a formula resolves to; false when it was never resolved.
  bool constant(const std::string& owner, const std::string& written, std::string& out_identity) const {
    return core().constant(owner, written, out_identity);
  }
  /// What a name written in a formula resolves to, where the facts keep it; nullptr when it was never resolved.
  const std::string* constantOf(const std::string& owner, const std::string& written) const { return core().constantOf(owner, written); }
  /// The definition a formula applies by the name it writes; "" when it names none.
  std::string definitionOf(const std::string& owner, const std::string& name) const {
    std::string out;
    constant(owner, "call:" + name, out);
    return out;
  }
  /// What a definition holds for, as derived so far; nullptr when nothing is derived for it.
  const drift::core::rules::Extension* derived(const std::string& definition) const { return core().derived(definition); }
  /// Adds a tuple a definition holds for, each name where the facts keep it; true when it is new (DS-770).
  bool derive(const std::string& definition, std::vector<const std::string*> tuple) { return core().derive(definition, std::move(tuple)); }
  /// Adds the tuples a solve kept, `count` rows of `arity` names one after another, as derive adds each (DS-885).
  void deriveRows(const std::string& definition, const std::string* const* rows, std::size_t count, std::size_t arity) {
    core().deriveRows(definition, rows, count, arity);
  }
  /// A solve starts reading the facts, and ends; while one reads, the facts refuse to grow (DS-381).
  void reading() const { core().reading(); }
  void done() const { core().done(); }

  /// Whether a name as a rule writes it points into a spec that was not read (REQ-00961-1): the model's.
  bool intoUnread(const std::string& written) const { return model_.specs().namesUnread(written); }
  /// The formulas of the model, by the identity of the rule, definition or table that writes each.
  const std::map<std::string, drift::core::rules::Formula>& formulas() const { return model_.formulas(); }
  /// Whether an entity is declared and of a kind of the language.
  bool kindIs(const std::string& id, model::Kind kind) const;
  /// The kind of an entity; false when the model holds none of that identity.
  bool kindOf(const std::string& id, model::Kind& out_kind) const;
  /// Whether an entity is declared (not expected) and of the kind a rule names.
  bool isOfKind(const std::string& id, const std::string& kind) const { return core().isOfKind(id, kind); }
  /// The same, the kind by its index: a bit, when the facts keep the name.
  bool isOfKind(const std::string* id, int kind) const { return core().isOfKind(id, kind); }
  /// The scope an entity is declared in; "" when the model holds none of that identity.
  std::string scopeOf(const std::string& id) const { return core().scopeOf(id); }
  /// Where an entity is written; empty when the model holds none of that identity.
  drift::core::finding::Location locationOf(const std::string& id) const;
  /// A field of an entity: its name, its identity or a field it writes; "" when the model holds none.
  std::string fieldOf(const std::string& id, const std::string& field) const { return core().fieldOf(id, field); }
  /// Whether a text has the shape of an artefact's id: capitals, a number and a revision (REQ-00001-1).
  static bool idShaped(const std::string& text);
  /// Whether an entity is declared, and not only expected.
  bool declared(const std::string& id) const { return core().declared(id); }
  /// Whether some entity of the model writes a field.
  bool written(const std::string& field) const { return core().written(field); }
  /// Whether some entity of the model writes this value in a field.
  bool written(const std::string& field, const std::string& value) const { return core().written(field, value); }
  /// Every field some entity of the model writes.
  std::set<std::string> writtenFields() const { return core().writtenFields(); }
  /// What an entity is, as a rule reads it with name(x), id(x) or kind(x) (DS-403).
  std::string propertyOf(const std::string& id, const std::string& property) const { return core().propertyOf(id, property); }
  /// Whether an entity carries a flag, as `m is abstract` reads it (DS-403).
  bool flagged(const std::string& id, const std::string& flag) const { return core().flagged(id, flag); }
  /// Keeps the pattern a formula matches against, compiled once by the validator (DS-403).
  void learn(const std::string& owner, const std::string& written, std::regex pattern) { core().learn(owner, written, std::move(pattern)); }
  /// The pattern a formula writes, as compiled; nullptr when it was never compiled.
  const std::regex* patternOf(const std::string& owner, const std::string& written) const { return core().patternOf(owner, written); }
  /// Whether the model keeps a rule: it has no breach.
  bool holds(const std::string& rule) const { return core().holds(rule); }
  /// What holds an entity, by contains, where the facts keep it; nullptr at the top.
  const std::string* parentOf(const std::string* id) const { return core().parentOf(id); }
  /// Each entity `id` holds, by contains, in the order the tree holds them, handed to `visit` until it returns false.
  template <class Visit>
  bool eachChild(const std::string* id, Visit&& visit) const {
    return core().eachChild(id, std::forward<Visit>(visit));
  }
  /// The steps of walking what `id` holds at any depth, by contains: an estimate for the solver alone.
  std::uint32_t heldCount(const std::string* id) const { return core().heldCount(id); }
  /// Whether `outer` holds `inner`, by contains, else by the box an artefact was written in (DS-268).
  bool contains(const std::string& outer, const std::string& inner) const { return core().contains(outer, inner); }
  /// What a call passes, as the sequence writes it: each parameter of the operation it calls with the argument in
  /// its place, in order; empty when the call or what it calls is not in the model.
  std::vector<std::pair<std::string, std::string>> argsTo(const std::string& call) const { return core().argsTo(call); }

 private:
  /// The core's facts, read; refused before index().
  const drift::core::rules::Facts& core() const;
  drift::core::rules::Facts& core();
  /// Whether the model keeps a rule, lent to the core's facts.
  bool breachless(const std::string& rule) const;

  const model::Model& model_;
  const model::Metamodel& metamodel_;
  std::unique_ptr<drift::core::facts::FactBase> base_;  ///< what FactsExport filled from the model, sealed
  std::unique_ptr<drift::core::rules::Facts> core_;     ///< the core's facts over it, read
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_FACTS_HPP
