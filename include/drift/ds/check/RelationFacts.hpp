#ifndef DRIFTSPEC_CHECK_RELATIONFACTS_HPP
#define DRIFTSPEC_CHECK_RELATIONFACTS_HPP

#include "drift/core/memory/Csr.hpp"

namespace drift {
namespace ds {
namespace check {

/// A relation both ways over ids: the targets of each source and the sources of each target, as stated.
struct RelationFacts {
  drift::core::memory::Csr forward;
  drift::core::memory::Csr backward;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_RELATIONFACTS_HPP
