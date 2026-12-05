#ifndef DRIFTSPEC_QUERY_EXIT_HPP
#define DRIFTSPEC_QUERY_EXIT_HPP

#include <string>

namespace drift {
namespace ds {
namespace query {

/// One way out of a call (DS-675): a return or a fail that ends a scenario, where it starts, as it reaches a caller.
struct Exit {
  std::string scenario;  ///< the scenario it ends, or the condition it is under
  std::string value;     ///< what it returns; "" for a fail
  std::string fails;     ///< the failure; "" for a return
  std::string from;      ///< the function it starts in, as written; "" when it starts in the call itself
  std::string origin;    ///< the identity of that function; "" when it starts in the call itself
};

}  // namespace query
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_QUERY_EXIT_HPP
