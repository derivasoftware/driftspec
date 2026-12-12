#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Shared.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/check/WalkthroughChecks.hpp"
#include "drift/ds/machine/Table.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/Paths.hpp"
#include "drift/ds/query/Filter.hpp"

namespace drift {
namespace ds {
namespace check {

std::string WalkthroughCheck::name() const { return "walkthroughs"; }

std::vector<std::string> WalkthroughCheck::needs() const {
  // the steps' relations to what they name, which the linker makes; a table's rows, which the rules' evaluator writes
  return {"linker", "rules"};
}

WalkthroughCheck::WalkthroughCheck(const Context& context)
    : context_(&context), model_(&context.model()), metamodel_(&context.metamodel()), resolver_(&context.resolver()) {}

std::vector<drift::core::finding::Finding> WalkthroughCheck::check() {
  found_.clear();
  WalkthroughChecks::run(*context_, found_);  // W-WALK-EMPTY: generated from the driftspec domain (DS-596, DS-1096)
  for (const auto& pair : model_->entities())
    if (pair.second.kind == model::Kind::Step) checkStep(pair.second);
  std::vector<drift::core::finding::Finding> out;
  out.swap(found_);
  return out;
}

void WalkthroughCheck::report(model::Code code, const model::Entity& step, const std::string& message,
                              const std::vector<std::string>& reads) {
  // the step is the subject: a door attaches it to the step, and the step names its walkthrough (DS-426); it binds the
  // declared ones of what it reads (DS-1121)
  found_.push_back(context_->bound(metamodel_->finding(code, step.id + " (" + step.name + ") " + message, step.location, step.id), reads));
}

std::set<std::string> WalkthroughCheck::rowsOf(const model::Entity& table) const {
  // what a table's rows stand for (DS-921): a written table's, each its first for's entity; a machine's, its operations
  std::set<std::string> out;
  const auto written = model_->tables().find(table.id);
  if (written != model_->tables().end())
    for (const std::string& id : written->second.ids)
      if (!id.empty()) out.insert(id);
  for (const auto& id : query::StateFilter(splitTrimmed(table.field("include"), ',')).machines(*model_)) {
    const machine::Table machine(*model_, *model_->find(id));  // named: its rows live as long as it does
    for (const machine::Row& row : machine.rows())
      if (!row.operation.empty()) out.insert(row.operation);
  }
  return out;
}

bool WalkthroughCheck::drawn(const std::string& id, const std::set<std::string>& shown) const {
  // a box is drawn when the diagram takes it; a member is drawn in the box that holds it: an operation in its
  // interface, a method, an attribute or an operator in its class. A box in a closed one is not drawn: its holder is
  if (shown.count(id)) return true;
  const model::Entity* e = model_->find(id);
  if (!e) return false;
  const bool member = e->kind == model::Kind::Method || e->kind == model::Kind::Attribute || e->kind == model::Kind::Operator ||
                      e->kind == model::Kind::Operation;
  if (!member) return false;
  std::string holder = e->scope;
  while (!holder.empty() && (holder.back() == '@' || holder.back() == ':')) holder.pop_back();
  return !holder.empty() && shown.count(holder);
}

void WalkthroughCheck::checkStep(const model::Entity& step) {
  const std::string show = step.field("show");
  const model::Entity* diagram = show.empty() ? nullptr : model_->find(model::Identity::ofDiagram(show).text());
  if (!show.empty() && !diagram) report(model::Code::W_WALK_UNDECLARED, step, "shows " + show + ", which is no diagram of the workspace");
  // the scenario of the behaviour the shown diagram draws
  const std::string scenario = step.field("scenario");
  if (diagram && !scenario.empty()) {
    // a scenario is a named branch of the behaviour, or a sequence written apart for it (`sequence X / s`)
    const model::Identity subject(diagram->field("include"));
    const bool apart = model_->find(subject.sequence(scenario).text()) != nullptr;
    if (!apart && !model::Paths(*model_).hasScenario(subject.sequence().text(), scenario))
      found_.push_back(context_->bound(metamodel_->finding(model::Code::W_SCENARIO_UNDECLARED,
                                                           step.id + " (" + step.name + ") shows " + show + " / " + scenario + ", and " +
                                                               diagram->field("include") + " has no scenario '" + scenario + "'",
                                                           step.location, step.id),
                                       {diagram->id}));  // the diagram it shows (DS-1121)
  }
  // what it lights, each named, and drawn by the diagram it shows: the diagram's own filter says what it draws
  std::set<std::string> shown;
  const bool filtered = diagram && diagram->field("kind") != "walkthrough";
  if (filtered)
    if (const auto filter = query::FilterFactory::of(*metamodel_, *diagram)) shown = filter->select(*model_);
  if (filtered && diagram->field("kind") == "table") shown.merge(rowsOf(*diagram));  // a table draws its rows (DS-921)
  std::set<std::string> lit;
  for (const auto& how : {std::pair<const char*, const char*>{"focus", "focuses"}, {"highlight", "highlights"}})
    for (const auto& written : splitTrimmed(step.field(how.first), ',')) {
      const std::string id = resolver_->resolve(written, "");
      if (id.empty() || !model_->find(id)) {
        report(model::Code::W_WALK_UNDECLARED, step, std::string(how.second) + " " + written + ", which nothing declares");
        continue;
      }
      lit.insert(id);
      if (filtered && !drawn(id, shown))
        report(model::Code::W_WALK_NOT_SHOWN, step, "lights " + id + ", which " + show + " does not draw", {id, diagram->id});
    }
  const std::string at = step.field("at");
  if (!at.empty()) {
    const std::string id = resolver_->resolve(at, "");
    if (id.empty() || !model_->find(id))
      report(model::Code::W_WALK_UNDECLARED, step, "points at " + at + ", which nothing declares");
    else if (!lit.count(id))
      report(model::Code::W_WALK_AT, step, "points at " + id + ", which it neither focuses nor highlights", {id});
  }
}

}  // namespace check
}  // namespace ds
}  // namespace drift
