#include "drift/ds/check/Evaluator.hpp"

#include "drift/ds/check/DsChecks.hpp"
#include "drift/ds/check/SeamFactory.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace check {

Evaluator::Evaluator(model::Model& model, const model::Metamodel& metamodel, const Resolver& resolver, bool everyBreach)
    : facts_(model, metamodel),
      domain_(SeamFactory::domain(metamodel, facts_)),
      names_(SeamFactory::names(resolver)),
      places_(SeamFactory::places(facts_)),
      checks_(DsChecks::of(metamodel)),
      output_(SeamFactory::output(model)),
      // the model's own formulas, never a copy: a body that matches nothing is known by its address, and a formula
      // restated through the output is written back into that same map
      evaluator_(*domain_, *names_, *places_, facts_, model.formulas(), checks_, *output_,
                 "message",  // the kind of DriftSpec's calls an arg literal reads
                 everyBreach) {}

}  // namespace check
}  // namespace ds
}  // namespace drift
