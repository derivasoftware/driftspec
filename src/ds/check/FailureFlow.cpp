#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/core/text/Text.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/SequenceTree.hpp"

namespace drift {
namespace ds {
namespace check {

std::string FailureFlow::name() const { return "failures"; }

// the calls must be resolved, and each behaviour bound to the operation it is the behaviour of
std::vector<std::string> FailureFlow::needs() const { return {"linker", "behaviour"}; }

FailureFlow::FailureFlow(Context& context) : context_(&context), model_(&context.model()) {}

// a requirement's story promises no failure: what its calls fail with escapes no operation of it (DDEV-1700)
bool FailureFlow::told(const std::string& subject) const {
  const model::Entity* e = model_->find(subject);
  return e && e->kind == model::Kind::Requirement;
}

std::vector<drift::core::finding::Finding> FailureFlow::run() {
  std::map<std::string, std::map<std::string, Escape>> escapes;  // operation -> failure -> how it escapes
  const std::vector<FailureBehaviour> read = behaviours();       // what no pass changes, read once (DS-885)
  while (pass(read, escapes)) {
  }
  write(escapes);
  markUnknown();
  return context_->take();
}

// Cost: nothing when no call reaches a spec not read (every design read alone or whole); otherwise one
// SequenceTree per sequence, built once, and each operation and each caller edge visited once: linear in the
// messages of the design.
void FailureFlow::markUnknown() {
  if (!model_->anyCallUnread()) return;
  std::map<std::string, std::vector<std::string>> callers;  // an operation, and the operations whose behaviour calls it
  std::vector<std::string> work;                            // the operations found unknown, their callers still to visit
  std::set<std::string> unknown;
  for (const auto& pair : model_->entities()) {
    const model::Entity& seq = pair.second;
    if (seq.kind != model::Kind::Sequence || seq.expected) continue;
    std::string operation;
    for (const auto& r : model_->index().relationsFromOfKind(seq.id, "behaviour-of")) operation = r.to;
    if (operation.empty() || told(operation)) continue;
    const model::SequenceTree tree(*model_, seq.id);
    for (const auto& id : tree.messages()) {
      if (model_->callsUnread(id) && unknown.insert(operation).second) work.push_back(operation);
      const std::string called = callee(id);
      if (!called.empty()) callers[called].push_back(operation);
    }
  }
  while (!work.empty()) {  // up every call chain: a caller of an unknown operation is unknown
    const std::string operation = work.back();
    work.pop_back();
    const auto it = callers.find(operation);
    if (it == callers.end()) continue;
    for (const auto& caller : it->second)
      if (unknown.insert(caller).second) work.push_back(caller);
  }
  for (const auto& operation : unknown) model_->failuresUnknown(operation);
}

std::set<std::string> FailureFlow::handledAround(const std::string& step) const {
  // up from the step: an attempt it is reached through by the attempt's own steps handles what its
  // handlers name; a handler's steps are not handled by the attempt that holds the handler
  std::set<std::string> out;
  std::string below = step;
  for (std::string up = model_->index().parent(step); !up.empty(); below = up, up = model_->index().parent(up)) {
    const model::Entity* frame = model_->find(up);
    if (!frame || frame->kind != model::Kind::Frame || frame->field("kind") != "attempt") continue;
    const model::Entity* from = model_->find(below);
    if (from && from->kind == model::Kind::Frame && from->field("kind") == "handler") continue;
    for (const auto& r : model_->index().relationsFrom(up)) {
      const model::Entity* h = r.kind == "contains" ? model_->find(r.to) : nullptr;
      if (h && h->kind == model::Kind::Frame && h->field("kind") == "handler") out.insert(h->field("failure"));
    }
  }
  return out;
}

std::string FailureFlow::originOf(const std::string& step, const std::string& sequence) const {
  // the scenario a failure starts in: the nearest frame around it that names one, else the behaviour's
  for (std::string up = model_->index().parent(step); !up.empty() && up != sequence; up = model_->index().parent(up)) {
    const model::Entity* frame = model_->find(up);
    if (frame && !frame->field("scenario").empty()) return model::Identity(sequence).withScenario(frame->field("scenario")).text();
  }
  return sequence;
}

bool FailureFlow::hasBehaviour(const std::string& operation) const {
  if (!model_->index().relationsToOfKind(operation, "behaviour-of").empty()) return true;
  return false;
}

std::string FailureFlow::callee(const std::string& message) const {
  const auto calls = model_->index().fromOfKind(message, "calls");
  return calls.empty() ? "" : calls.front().to;
}

std::vector<FailureBehaviour> FailureFlow::behaviours() const {
  std::vector<FailureBehaviour> out;
  for (const auto& pair : model_->entities()) {
    const model::Entity& seq = pair.second;
    if (seq.kind != model::Kind::Sequence || seq.expected) continue;
    std::string operation;
    for (const auto& r : model_->index().relationsFromOfKind(seq.id, "behaviour-of")) operation = r.to;
    if (operation.empty() || told(operation)) continue;
    FailureBehaviour behaviour{seq.id, operation, {}};
    const model::SequenceTree tree(*model_, seq.id);
    for (const auto& id : tree.messages()) {
      const model::Entity* m = model_->find(id);
      if (!m) continue;
      behaviour.steps.push_back(FailureStep{id, m->field("fails"), handledAround(id), callee(id)});
    }
    out.push_back(std::move(behaviour));
  }
  return out;
}

bool FailureFlow::pass(const std::vector<FailureBehaviour>& behaviours,
                       std::map<std::string, std::map<std::string, Escape>>& out_escapes) const {
  bool changed = false;
  for (const auto& pair : model_->entities()) {  // what has no behaviour fails as its signature says (DS-189)
    const model::Entity& op = pair.second;
    const bool operation = op.kind == model::Kind::Method || op.kind == model::Kind::Function || op.kind == model::Kind::Operation;
    if (!operation || op.expected || op.field("fails").empty() || hasBehaviour(op.id)) continue;
    for (const auto& name : drift::core::text::splitTrimmed(op.field("fails"), ',')) {
      if (name == "nothing" || out_escapes[op.id].count(name)) continue;
      out_escapes[op.id][name] = Escape{{op.id}, op.id};
      changed = true;
    }
  }
  for (const FailureBehaviour& behaviour : behaviours) {
    const std::string& operation = behaviour.operation;
    auto& own = out_escapes[operation];
    for (const FailureStep& step : behaviour.steps) {
      const std::set<std::string>& handled = step.handled;
      const std::string& fails = step.fails;
      if (!fails.empty() && !handled.count(fails) && !own.count(fails)) {  // it starts here
        own[fails] = Escape{{operation}, originOf(step.id, behaviour.sequence)};
        changed = true;
      }
      const std::string& called = step.called;
      if (called.empty() || called == operation) continue;
      const auto below = out_escapes.find(called);
      if (below == out_escapes.end()) continue;
      for (const auto& e : below->second) {
        if (handled.count(e.first) || own.count(e.first)) continue;  // handled here, or known to escape already
        Escape up{{operation}, e.second.origin};
        up.through.insert(up.through.end(), e.second.through.begin(), e.second.through.end());
        own[e.first] = up;
        changed = true;
      }
    }
  }
  return changed;
}

void FailureFlow::write(const std::map<std::string, std::map<std::string, Escape>>& escapes) {
  for (const auto& op : escapes) {
    if (!model_->find(op.first) || op.second.empty()) continue;
    std::vector<std::string> names;
    for (const auto& f : op.second) {
      names.push_back(f.first);
      model_->annotate(op.first, "escape." + f.first, drift::core::text::join(f.second.through, " -> ") + " from " + f.second.origin);
    }
    model_->annotate(op.first, "escapes", drift::core::text::join(names, ", "));
  }
}

}  // namespace check
}  // namespace ds
}  // namespace drift
