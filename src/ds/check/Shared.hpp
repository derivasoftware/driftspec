#ifndef DRIFTSPEC_CHECK_SHARED_HPP
#define DRIFTSPEC_CHECK_SHARED_HPP

#include <sstream>
#include <string>
#include <vector>

#include "drift/core/text/Text.hpp"

// small text helpers the steps of the check share; not part of any interface
namespace drift {
namespace ds {
namespace check {

using drift::core::text::join;
using drift::core::text::splitTrimmed;

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_SHARED_HPP
