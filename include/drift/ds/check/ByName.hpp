#ifndef DRIFTSPEC_CHECK_BYNAME_HPP
#define DRIFTSPEC_CHECK_BYNAME_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace drift {
namespace ds {
namespace check {

/// Each name's tuples at one position of a definition, by the order they came in, and how many tuples are in it
/// (REQ-00756-1).
struct ByName {
  std::unordered_map<const std::string*, std::vector<std::uint32_t>> rows;
  std::size_t done = 0;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_BYNAME_HPP
