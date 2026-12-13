#ifndef DRIFTSPEC_API_TOUCHED_HPP
#define DRIFTSPEC_API_TOUCHED_HPP

#include <map>
#include <string>

namespace drift {
namespace ds {
namespace api {

/// What one side of a step of a design's line touched in one box (DS-1153, REQ-01605-1): the box's own change, by its
/// code ("" when only its rows changed), and its rows' changes by the row's name.
struct Touched {
  std::string box;
  std::map<std::string, std::string> rows;
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_TOUCHED_HPP
