#ifndef DRIFTSPEC_CHECK_FAILURE_STEP_HPP
#define DRIFTSPEC_CHECK_FAILURE_STEP_HPP

#include <set>
#include <string>

namespace drift {
namespace ds {
namespace check {

/// A message of a behaviour as the failure flow reads it on every pass: what it fails with, what the attempts around
/// it handle, and the operation it calls; none of it changes from one pass to the next, so it is read once (DS-885).
struct FailureStep {
  std::string id;
  std::string fails;
  std::set<std::string> handled;
  std::string called;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif
