#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <vector>

#include "Shared.hpp"
#include "drift/ds/check/Evaluator.hpp"
#include "drift/ds/check/RuleChecks.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

std::string RuleCheck::name() const { return "rules"; }

std::vector<std::string> RuleCheck::needs() const {
  // rules range over the finished model: relations, calls and derived fields
  return {"linker", "behaviour", "derivation"};
}

RuleCheck::RuleCheck(Context& context, bool everyBreach)
    : context_(&context),
      model_(&context.model()),
      metamodel_(&context.metamodel()),
      resolver_(&context.resolver()),
      everyBreach_(everyBreach) {}

std::vector<drift::core::finding::Finding> RuleCheck::run() {
  checkRules();
  return context_->take();
}

// A rule makes a requirement real (REQ-00095-2), or holds a constraint (DS-110): it answers to one, and says
// what holds or what must never happen, once; a definition says in which cases it holds. Then every rule is
// evaluated over the model (REQ-00096-1).
void RuleCheck::checkRules() {
  // W-RULE-NO-REQUIREMENT, W-DEFINITION-NO-CASE and W-RULE-NO-CLAIM: generated from the driftspec domain (DS-596;
  // DS-1087, DS-1088)
  std::vector<drift::core::finding::Finding> generated;
  RuleChecks::run(*context_, generated);
  for (auto& f : generated) context_->report(std::move(f));
  // what a rule's evaluation names, in its findings' bound, kept where declared (DS-1121)
  for (auto& f : Evaluator(*model_, *metamodel_, *resolver_, everyBreach_).run()) context_->report(context_->declared(std::move(f)));
}

}  // namespace check
}  // namespace ds
}  // namespace drift
