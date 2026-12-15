#ifndef DRIFTSPEC_CHECK_DSNAMES_HPP
#define DRIFTSPEC_CHECK_DSNAMES_HPP

#include <string>

#include "drift/core/rules/INames.hpp"
#include "drift/ds/check/Resolver.hpp"

namespace drift {
namespace ds {
namespace check {

/// How DriftSpec resolves a written name in a scope, lent to the core's rule engine (DS-1201 T4-0): its resolver's.
class DsNames : public drift::core::rules::INames {
 public:
  explicit DsNames(const Resolver& resolver) : resolver_(resolver) {}
  std::string resolve(const std::string& name, const std::string& scope) const override { return resolver_.resolve(name, scope); }

 private:
  const Resolver& resolver_;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_DSNAMES_HPP
