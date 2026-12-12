#ifndef DRIFTSPEC_FORMAT_REQUIREMENTENTRY_HPP
#define DRIFTSPEC_FORMAT_REQUIREMENTENTRY_HPP

#include <string>

namespace drift {
namespace ds {
namespace format {

/// What the report's order reads of a use case, requirement or constraint (DS-270): its identity, its kind and the one it
/// sits under.
struct RequirementEntry {
  std::string id;
  std::string kind;    ///< usecase, requirement, constraint, or a kind the three do not name
  std::string parent;  ///< the one it sits under; empty at the top
};

}  // namespace format
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_FORMAT_REQUIREMENTENTRY_HPP
