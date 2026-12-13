#ifndef DRIFTSPEC_API_LINEENTRY_HPP
#define DRIFTSPEC_API_LINEENTRY_HPP

#include <cstdint>
#include <map>
#include <string>

#include "drift/ds/api/Tick.hpp"

namespace drift {
namespace ds {
namespace api {

/// One version of a design's line as its chart shows it (DS-1153, REQ-01605-1): its tick; for a step, which step it
/// is, how many elements each kind of change marks and the entities before and after; for a version that does not
/// read, why, a gap in the chart.
struct LineEntry {
  Tick tick;
  std::int64_t step = -1;  ///< the step's place in the line's steps; -1 for a version that does not read
  std::map<std::string, std::int64_t> counts;
  std::int64_t entitiesBefore = 0;
  std::int64_t entitiesAfter = 0;
  std::string why;  ///< a version that does not read: its first syntax finding
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_LINEENTRY_HPP
