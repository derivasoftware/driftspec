#ifndef DRIFTSPEC_CHECK_DSCHECKS_HPP
#define DRIFTSPEC_CHECK_DSCHECKS_HPP

#include "drift/core/rules/Checks.hpp"
#include "drift/ds/model/Code.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace check {

/// DriftSpec's checks lent to the core's rule engine (DS-1201 T4-0): its catalogue, and the code it tells at each place
/// of the engine that tells a finding, in RuleCode's order.
class DsChecks {
 public:
  static drift::core::rules::Checks<model::Code> of(const model::Metamodel& metamodel);
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_DSCHECKS_HPP
