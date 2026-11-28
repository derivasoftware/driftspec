#ifndef DRIFTSPEC_MODEL_SEVERITY_HPP
#define DRIFTSPEC_MODEL_SEVERITY_HPP

#include <cstddef>

#include "drift/core/finding/SeverityId.hpp"

namespace ds {
namespace model {

/// How much a finding weighs (DS-379). What each one means, its printed name, whether it fails the check, whether it
/// is kept apart and what an editor shows it as, is a row of the metamodel's severity table: a new severity is one
/// value here and one row there, and every reader asks the row.
using SeverityId = drift::core::finding::SeverityId;

/// driftspec's three severities, as places in the severity table the metamodel hands driftcore's catalogue (DS-604).
struct Severity {
  static constexpr SeverityId error{0};
  static constexpr SeverityId warning{1};
  static constexpr SeverityId coverage{2};  ///< something not yet written: answered when asked, kept apart (DS-216)
};

}  // namespace model
}  // namespace ds

#endif  // DRIFTSPEC_MODEL_SEVERITY_HPP
