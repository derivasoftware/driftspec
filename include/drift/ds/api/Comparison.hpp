#ifndef DRIFTSPEC_API_COMPARISON_HPP
#define DRIFTSPEC_API_COMPARISON_HPP

#include "drift/core/delta/Correspondence.hpp"
#include "drift/core/delta/ModelDelta.hpp"
#include "drift/core/facts/FactBase.hpp"

namespace drift {
namespace ds {
namespace api {

/// Two versions of a design compared (DS-1099, DS-1153): both models written as facts, the ladder's pairs between
/// them with ds's hints, and the delta read through those pairs. What changesFrom and overlayFrom say is read from it.
struct Comparison {
  drift::core::facts::FactBase was;
  drift::core::facts::FactBase now;
  drift::core::delta::Correspondence pairs;
  drift::core::delta::ModelDelta delta;
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_COMPARISON_HPP
