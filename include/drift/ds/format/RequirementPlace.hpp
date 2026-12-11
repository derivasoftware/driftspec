#ifndef DRIFTSPEC_FORMAT_REQUIREMENTPLACE_HPP
#define DRIFTSPEC_FORMAT_REQUIREMENTPLACE_HPP

#include <cstddef>

namespace drift {
namespace ds {
namespace format {

/// Where an entry stands in the report's order (DS-270): which of the entries it is, and how deep in its tree.
struct RequirementPlace {
  std::size_t at;  ///< its index among the entries ordered
  int depth;       ///< 0 at the top of its tree
};

}  // namespace format
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_FORMAT_REQUIREMENTPLACE_HPP
