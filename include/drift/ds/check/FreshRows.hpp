#ifndef DRIFTSPEC_CHECK_FRESHROWS_HPP
#define DRIFTSPEC_CHECK_FRESHROWS_HPP

#include <cstddef>

namespace drift {
namespace ds {
namespace check {

/// What one call of a body reads in a pass of a recursive definition (REQ-00755-1): not all its definition holds, but the
/// tuples the pass before found, by the order they came in.
struct FreshRows {
  std::size_t literal = 0;  ///< which literal of the body
  std::size_t from = 0;     ///< the first of those tuples
  std::size_t to = 0;       ///< one past the last
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_FRESHROWS_HPP
