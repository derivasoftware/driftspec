#include "drift/ds/check/Facts.hpp"

#include <regex>
#include <stdexcept>

#include "drift/core/rules/FactsCallbacks.hpp"
#include "drift/ds/export/FactsExport.hpp"

namespace drift {
namespace ds {
namespace check {

// The facts a rule is evaluated over: driftcore's rules facts over the base FactsExport fills from the model, by the
// words it lends (DS-1201, DS-1210); what holds is the model's, lent to them.
void Facts::index() {
  if (core_) throw std::logic_error("the facts are read once: a binding points into them");
  base_ = std::make_unique<drift::core::facts::FactBase>();
  exporter::FactsExport(metamodel_).fill(model_, {}, *base_);
  core_ = std::make_unique<drift::core::rules::Facts>(*base_, exporter::FactsExport::words());
  drift::core::rules::FactsCallbacks callbacks;
  callbacks.holds = [this](const std::string& rule) { return breachless(rule); };
  core_->callbacks(std::move(callbacks));
  core_->index();
}

const drift::core::rules::Facts& Facts::core() const {
  if (!core_) throw std::logic_error("the facts are asked before they are read");
  return *core_;
}

drift::core::rules::Facts& Facts::core() {
  if (!core_) throw std::logic_error("the facts are asked before they are read");
  return *core_;
}

bool Facts::kindIs(const std::string& id, model::Kind kind) const {
  const model::Entity* e = model_.find(id);
  return e && e->kind == kind;
}

bool Facts::kindOf(const std::string& id, model::Kind& out_kind) const {
  const model::Entity* e = model_.find(id);
  if (!e) return false;
  out_kind = e->kind;
  return true;
}

drift::core::finding::Location Facts::locationOf(const std::string& id) const {
  const model::Entity* e = model_.find(id);
  return e ? e->location : drift::core::finding::Location{};
}

bool Facts::idShaped(const std::string& text) {
  static const std::regex kId("[A-Z]+-[0-9]+-[0-9]+");
  return std::regex_match(text, kId);
}

bool Facts::breachless(const std::string& rule) const {
  const auto broken = model_.breaches().find(rule);
  return broken == model_.breaches().end() || broken->second.empty();
}

}  // namespace check
}  // namespace ds
}  // namespace drift
