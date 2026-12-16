#include "drift/ds/check/SeamFactory.hpp"

#include "drift/ds/check/DsDomain.hpp"
#include "drift/ds/check/DsNames.hpp"
#include "drift/ds/check/DsPlaces.hpp"
#include "drift/ds/check/ModelOutput.hpp"

namespace drift {
namespace ds {
namespace check {

std::unique_ptr<const drift::core::rules::IDomain> SeamFactory::domain(const model::Metamodel& metamodel, const Facts& facts) {
  return std::make_unique<DsDomain>(metamodel, facts);
}

std::unique_ptr<const drift::core::rules::INames> SeamFactory::names(const Resolver& resolver) {
  return std::make_unique<DsNames>(resolver);
}

std::unique_ptr<const drift::core::rules::IPlaces> SeamFactory::places(const Facts& facts) { return std::make_unique<DsPlaces>(facts); }

std::unique_ptr<drift::core::rules::IOutput> SeamFactory::output(model::Model& model) { return std::make_unique<ModelOutput>(model); }

}  // namespace check
}  // namespace ds
}  // namespace drift
