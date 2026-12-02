#ifndef DRIFTSPEC_CHECK_KINDFACTS_HPP
#define DRIFTSPEC_CHECK_KINDFACTS_HPP

#include <string>
#include <vector>

#include "drift/core/memory/Bitset.hpp"

namespace drift {
namespace ds {
namespace check {

/// The declared entities of a kind: their names in order, where the facts keep them, and the set of their ids.
struct KindFacts {
  std::vector<const std::string*> members;
  drift::core::memory::Bitset bits;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_KINDFACTS_HPP
