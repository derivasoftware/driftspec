#include "drift/ds/check/ModelOutput.hpp"

#include <utility>

namespace drift {
namespace ds {
namespace check {

void ModelOutput::breach(const std::string& rule, drift::core::rules::Breach breach) { model_.breach(rule, std::move(breach)); }

void ModelOutput::tabulate(const std::string& table, drift::core::rules::Tabulated tabulated) {
  model_.tabulate(table, std::move(tabulated));
}

void ModelOutput::restate(const std::string& id, const drift::core::rules::Formula& formula) { model_.state(id, formula); }

}  // namespace check
}  // namespace ds
}  // namespace drift
