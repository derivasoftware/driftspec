#ifndef DRIFTSPEC_CHECK_COREFORMULA_HPP
#define DRIFTSPEC_CHECK_COREFORMULA_HPP

#include "drift/core/rules/Formula.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// A formula as DriftSpec's model keeps it and as the core's rule engine reads it (DS-1201 T4-0): the same parts, field
/// for field, so each copies into the other and back unchanged. A bridge while ds keeps its own formula types: DS-1202
/// puts ds on the core's and deletes this class.
class CoreFormula {
 public:
  static drift::core::rules::Formula toCore(const model::Formula& formula);
  static model::Formula toDs(const drift::core::rules::Formula& formula);

 private:
  static drift::core::rules::Literal toCore(const model::Literal& literal);
  static model::Literal toDs(const drift::core::rules::Literal& literal);
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_COREFORMULA_HPP
