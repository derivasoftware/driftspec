#include "drift/ds/check/DsChecks.hpp"

namespace drift {
namespace ds {
namespace check {

drift::core::rules::Checks<model::Code> DsChecks::of(const model::Metamodel& metamodel) {
  return drift::core::rules::Checks<model::Code>(
      metamodel.catalogue(), {model::Code::E_RULE_UNKNOWN, model::Code::E_RULE_ARITY, model::Code::E_RULE_UNSAFE,
                              model::Code::E_RULE_UNSTRATIFIED, model::Code::E_RULE_PATTERN, model::Code::E_RULE_RESERVED,
                              model::Code::E_RULE_BROKEN, model::Code::W_RULE_BROKEN, model::Code::W_RULE_NEVER_MATCHES});
}

}  // namespace check
}  // namespace ds
}  // namespace drift
