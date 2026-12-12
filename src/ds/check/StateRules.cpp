#include <string>
#include <vector>

#include "drift/ds/check/Steps.hpp"
#include "drift/ds/machine/Machine.hpp"

namespace drift {
namespace ds {
namespace check {

std::string StateRules::name() const { return "states"; }

std::vector<std::string> StateRules::needs() const { return {"linker"}; }

StateRules::StateRules(const Context& context) : context_(&context) {}

std::vector<drift::core::finding::Finding> StateRules::check() {
  std::vector<drift::core::finding::Finding> found;
  for (const auto& pair : context_->model().entities()) {
    const model::Entity& e = pair.second;
    if (e.kind != model::Kind::State || e.rules.empty()) continue;
    for (const drift::core::finding::Finding& fault : machine::Machine(context_->model(), e).faults(context_->metamodel()))
      found.push_back(context_->declared(fault));  // the declared ones of what it names (DS-1121)
  }
  return found;
}

}  // namespace check
}  // namespace ds
}  // namespace drift
