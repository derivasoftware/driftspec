#ifndef DRIFTSPEC_CHECK_MODELOUTPUT_HPP
#define DRIFTSPEC_CHECK_MODELOUTPUT_HPP

#include <string>

#include "drift/core/rules/IOutput.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// Where the core's rule engine writes what it answers, in DriftSpec (DS-1201 T4-0): into the model, which keeps the
/// breaches, the tables, what each rule speaks of and each formula with its names resolved, as it did before.
class ModelOutput : public drift::core::rules::IOutput {
 public:
  explicit ModelOutput(model::Model& model) : model_(model) {}
  void breach(const std::string& rule, drift::core::rules::Breach breach) override;
  void tabulate(const std::string& table, drift::core::rules::Tabulated tabulated) override;
  void speak(const std::string& rule, const std::string& entity) override { model_.speak(rule, entity); }
  void restate(const std::string& id, const drift::core::rules::Formula& formula) override;

 private:
  model::Model& model_;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_MODELOUTPUT_HPP
