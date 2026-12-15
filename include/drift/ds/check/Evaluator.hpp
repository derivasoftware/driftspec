#ifndef DRIFTSPEC_CHECK_EVALUATOR_HPP
#define DRIFTSPEC_CHECK_EVALUATOR_HPP

#include <cstddef>
#include <memory>
#include <vector>

#include "drift/core/rules/Checks.hpp"
#include "drift/core/rules/Evaluator.hpp"
#include "drift/core/rules/IDomain.hpp"
#include "drift/core/rules/INames.hpp"
#include "drift/core/rules/IOutput.hpp"
#include "drift/core/rules/IPlaces.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/model/Code.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// Evaluates the structural rules over the model (REQ-00096-1): Datalog with stratified negation over a finite model,
/// so every rule is decided. The core's evaluator decides them (DS-1201 T4-2): ds lends it the model as facts, its
/// language, names, places and checks through the core's seams, and its formulas as the model keeps them, and is
/// handed back the breaches, the tables and the restated formulas, which it writes into the model.
class Evaluator {
 public:
  /// Evaluates over `model`, written in `metamodel` (DS-351), asking `resolver` what a name means. With
  /// `everyBreach`, each breach of a rule is its own finding; else a rule's findings stop at a few (DS-1140).
  Evaluator(model::Model& model, const model::Metamodel& metamodel, const Resolver& resolver, bool everyBreach = false);

  /// Validate every formula, compute the definitions and report each rule that the model breaks: breaches go into the
  /// model, findings come back to the step that runs it.
  std::vector<drift::core::finding::Finding> run() { return evaluator_.run(); }
  /// How many steps deciding the rules has taken, as the solver counts them (CST-00719-1).
  std::size_t steps() const { return evaluator_.steps(); }

 private:
  Facts facts_;
  /// DriftSpec's language, names, places, checks and output, lent through the core rule engine's seams (DS-1201 T4-0)
  std::unique_ptr<const drift::core::rules::IDomain> domain_;
  std::unique_ptr<const drift::core::rules::INames> names_;
  std::unique_ptr<const drift::core::rules::IPlaces> places_;
  drift::core::rules::Checks<model::Code> checks_;
  std::unique_ptr<drift::core::rules::IOutput> output_;
  drift::core::rules::Evaluator<Facts, model::Code> evaluator_;  ///< the core's (DS-1201 T4-2)
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif
