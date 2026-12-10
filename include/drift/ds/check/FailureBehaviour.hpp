#ifndef DRIFTSPEC_CHECK_FAILURE_BEHAVIOUR_HPP
#define DRIFTSPEC_CHECK_FAILURE_BEHAVIOUR_HPP

#include <string>
#include <vector>

#include "drift/ds/check/FailureStep.hpp"

namespace drift {
namespace ds {
namespace check {

/// A behaviour the failure flow passes over: its sequence, the operation it is of, and its messages in the order
/// written (DS-885).
struct FailureBehaviour {
  std::string sequence;
  std::string operation;
  std::vector<FailureStep> steps;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif
