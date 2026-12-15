#include "drift/ds/check/ModelOutput.hpp"

#include <utility>

#include "drift/ds/check/CoreFormula.hpp"

namespace drift {
namespace ds {
namespace check {

void ModelOutput::breach(const std::string& rule, drift::core::rules::Breach breach) {
  model_.breach(rule, {std::move(breach.bindings), std::move(breach.witness), breach.location});
}

void ModelOutput::tabulate(const std::string& table, drift::core::rules::Tabulated tabulated) {
  model_.tabulate(table, {std::move(tabulated.columns), std::move(tabulated.rows), std::move(tabulated.kinds), std::move(tabulated.ids)});
}

void ModelOutput::restate(const std::string& id, const drift::core::rules::Formula& formula) {
  model_.state(id, CoreFormula::toDs(formula));
}

}  // namespace check
}  // namespace ds
}  // namespace drift
