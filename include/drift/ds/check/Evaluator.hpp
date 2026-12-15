#ifndef DRIFTSPEC_CHECK_EVALUATOR_HPP
#define DRIFTSPEC_CHECK_EVALUATOR_HPP

#include <cstddef>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "drift/core/rules/Checks.hpp"
#include "drift/core/rules/IDomain.hpp"
#include "drift/core/rules/INames.hpp"
#include "drift/core/rules/IOutput.hpp"
#include "drift/core/rules/IPlaces.hpp"
#include "drift/core/rules/RuleCode.hpp"
#include "drift/core/rules/RuleValidator.hpp"
#include "drift/core/rules/Solver.hpp"
#include "drift/core/rules/Strata.hpp"
#include "drift/core/rules/Variables.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// Evaluates the structural rules over the model (REQ-00096-1): Datalog with stratified negation over
/// a finite model, so every rule is decided. A definition is computed bottom-up to its fixpoint; a
/// rule is broken by every binding of its ranges where its holds has no answer, or its never has one.
/// It directs (DS-380): the facts read the model, the validator checks each formula, the strata order the
/// definitions and the solver answers bodies over the facts; it writes what the rules say into the model.
class Evaluator {
 public:
  /// Evaluates over `model`, written in `metamodel` (DS-351), asking `resolver` what a name means. With
  /// `everyBreach`, each breach of a rule is its own finding; else a rule's findings stop at kReportsPerRule (DS-1140).
  Evaluator(model::Model& model, const model::Metamodel& metamodel, const Resolver& resolver, bool everyBreach = false);

  /// Validate every formula, compute the definitions and report each rule that the model breaks.
  /// Evaluate every rule: breaches go into the model, findings come back to the step that runs it.
  std::vector<drift::core::finding::Finding> run();
  /// How many steps deciding the rules has taken, as the solver counts them (CST-00719-1).
  std::size_t steps() const { return solver_.steps(); }

 private:
  /// How many findings a broken rule gets before the rest are counted in one; every breach is kept.
  static constexpr std::size_t kReportsPerRule = 10;

  /// Reads a word that names an artefact or a top-level package as that entity, and no variable (REQ-00751-1).
  void nameEntities();
  void computeDefinitions();
  /// The definitions of a stratum that reach themselves, from what one pass found until none finds more.
  void reachFixpoint(const std::vector<std::string>& definitions);
  /// Solves a case of a definition and keeps its answers; with `fresh`, from what the pass before found alone.
  void deriveCase(const std::string& definition, const std::vector<drift::core::rules::Literal>& body,
                  const drift::core::rules::FreshRows* fresh);
  void evaluateRule(const std::string& id, const drift::core::rules::Formula& formula);
  /// The bindings of a never rule's ranges and where for which its claim has an answer (DS-707), in the order the
  /// evaluator keeps its subjects: the ranges, the where and the claim solved as one body, each step from the literal
  /// with the fewest facts, instead of every binding of the ranges and then the claim for each. Empty when nothing
  /// breaks the rule.
  /// Whether a never rule is cheaper answered from its claim's side (DS-707): when the fewest facts a literal of its where
  /// or claim answers from are fewer than the bindings walking its ranges makes.
  bool claimDrives(const std::string& id, const drift::core::rules::Formula& formula) const;
  std::vector<std::vector<const std::string*>> breakers(const std::string& id, const drift::core::rules::Formula& formula,
                                                        const drift::core::rules::Variables& variables);
  /// A table (DS-268): a row per binding of its ranges that passes its where, a cell per column.
  void tabulate(const std::string& id, const drift::core::rules::Formula& formula);
  /// What a range of a table can bind, when its where asks `x.f = "text"` of the range's variable (DS-940): only the
  /// entities of its kind, inside `scope` when it is one, whose field reads so, from an index built once per (kind,
  /// scope, field) for the evaluation; null when the where asks no such thing, and the range walks them all.
  const std::vector<const std::string*>* equalTo(const drift::core::rules::Range& range, const std::string& scope,
                                                 const std::vector<drift::core::rules::Literal>& filter);
  /// Whether a rule was evaluated, so that keeping it says something of the model (REQ-00753-1).
  bool decided(const std::string& rule) const;
  /// Whether a body has a literal that matches nothing, or applies a definition each of whose cases does; `asked` holds the
  /// definitions on the way here.
  bool matchesNothing(const std::string& owner, const std::vector<drift::core::rules::Literal>& body, std::set<std::string>& asked) const;
  void report(drift::core::rules::RuleCode code, const std::string& owner, const std::string& message,
              const drift::core::finding::Location& at);
  /// What a never's answer went through in each definition its claim applies (DS-438): the first case of the
  /// definition that holds for the arguments the answer gives, as the bindings that case adds, "(depends: m = a::k)";
  /// "" when no definition is applied, or the case that holds binds nothing beyond its parameters.
  std::string through(const std::string& owner, const std::vector<drift::core::rules::Literal>& claim,
                      const drift::core::rules::Variables& variables, const std::vector<const std::string*>& answer) const;
  /// Bindings as the message of a finding writes them: x = a, y = b.
  static std::string describe(const std::vector<std::pair<std::string, std::string>>& bindings);

  model::Model& model_;  ///< written: the breaches and the tables the rules say; read through the facts
  const model::Metamodel& metamodel_;
  Facts facts_;
  /// DriftSpec's language, names, places and checks, lent through the core rule engine's seams (DS-1201 T4-0)
  std::unique_ptr<const drift::core::rules::IDomain> domain_;
  std::unique_ptr<const drift::core::rules::INames> names_;
  std::unique_ptr<const drift::core::rules::IPlaces> places_;
  drift::core::rules::Checks<model::Code> checks_;
  std::unique_ptr<drift::core::rules::IOutput> output_;  ///< where the breaches, the tables and the restated formulas go: the model
  drift::core::rules::RuleValidator<Facts, model::Code> validator_;  ///< the core's: whether each formula is well formed (DS-1201 T4-1)
  drift::core::rules::Strata<Facts> strata_;
  drift::core::rules::Solver<Facts> solver_;
  std::size_t reportsPerRule_;  ///< kReportsPerRule, or no limit when every breach is asked for (DS-1140)
  std::vector<drift::core::finding::Finding> found_;
  std::set<std::string> invalid_;                                   ///< formulas with an error: not evaluated
  std::map<std::string, drift::core::rules::Variables> variables_;  ///< each formula's variables and their slots (DS-381)
  /// Each never rule's ranges, where and claim as one body, the where of a formula of its own (DS-707): kept while the
  /// evaluator lives, so the solver's compiled bodies, kept by address, stay valid.
  std::map<std::string, drift::core::rules::Formula> drives_;
  /// (kind, scope, field) -> how the field reads in a comparison -> the entities that read so, in the order the range
  /// walks them (DS-940)
  std::map<std::tuple<std::string, std::string, std::string>, std::map<std::string, std::vector<const std::string*>>> equal_;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif
