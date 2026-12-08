#ifndef DRIFTSPEC_BIND_VARIABLEBINDER_HPP
#define DRIFTSPEC_BIND_VARIABLEBINDER_HPP

#include <string>
#include <vector>

#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/INodeBinder.hpp"
#include "drift/ds/bind/MemberBinder.hpp"

namespace drift {
namespace ds {
namespace bind {

/// A variable of a module (DS-26): its attribute, bound as a class's is, the module in the class's place.
class VariableBinder : public INodeBinder {
 public:
  explicit VariableBinder(const MemberBinder& members) : members_(members) {}
  std::vector<std::string> kinds() const override;
  void bind(TSNode node, const BindContext& ctx) const override;

 private:
  const MemberBinder& members_;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_VARIABLEBINDER_HPP
