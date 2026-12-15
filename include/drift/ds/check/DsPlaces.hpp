#ifndef DRIFTSPEC_CHECK_DSPLACES_HPP
#define DRIFTSPEC_CHECK_DSPLACES_HPP

#include <string>

#include "drift/core/finding/Location.hpp"
#include "drift/core/rules/IPlaces.hpp"
#include "drift/ds/check/Facts.hpp"

namespace drift {
namespace ds {
namespace check {

/// Where DriftSpec read an entity, lent to the core's rule engine (DS-1201 T4-0): the place its model keeps, absolute
/// and with its end.
class DsPlaces : public drift::core::rules::IPlaces {
 public:
  explicit DsPlaces(const Facts& facts) : facts_(facts) {}
  drift::core::finding::Location of(const std::string& id) const override { return facts_.locationOf(id); }

 private:
  const Facts& facts_;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_DSPLACES_HPP
