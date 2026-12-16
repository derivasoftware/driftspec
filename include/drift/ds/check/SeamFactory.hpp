#ifndef DRIFTSPEC_CHECK_SEAMFACTORY_HPP
#define DRIFTSPEC_CHECK_SEAMFACTORY_HPP

#include <memory>

#include "drift/core/rules/IDomain.hpp"
#include "drift/core/rules/INames.hpp"
#include "drift/core/rules/IOutput.hpp"
#include "drift/core/rules/IPlaces.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// The one place that names DriftSpec's answers to the core rule engine's seams (DS-1201 T4-0): the evaluator holds
/// them by the seams alone, as every class reaches a family, through its interface.
class SeamFactory {
 public:
  static std::unique_ptr<const drift::core::rules::IDomain> domain(const model::Metamodel& metamodel, const Facts& facts);
  static std::unique_ptr<const drift::core::rules::INames> names(const Resolver& resolver);
  static std::unique_ptr<const drift::core::rules::IPlaces> places(const Facts& facts);
  static std::unique_ptr<drift::core::rules::IOutput> output(model::Model& model);
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_SEAMFACTORY_HPP
