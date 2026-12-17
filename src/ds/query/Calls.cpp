#include "drift/ds/query/Calls.hpp"

#include <memory>

#include "drift/ds/model/Index.hpp"

namespace drift {
namespace ds {
namespace query {

std::vector<std::string> Calls::behaviours(const std::string& subject) const {
  std::vector<std::string> out;
  for (const auto& r : model_.index().relationsToOfKind(subject, "behaviour-of")) {
    const model::Entity* sequence = model_.find(r.from);
    if (sequence && sequence->kind == model::Kind::Sequence) out.push_back(r.from);
  }
  return out;
}

const Calls& Calls::over(const model::Model& model) {
  static const std::string kKey = "query::Calls";
  auto kept = std::static_pointer_cast<const Calls>(model.derived(kKey));
  if (!kept) {
    kept = std::make_shared<const Calls>(model);
    model.keep(kKey, kept);
  }
  return *kept;  // the model keeps it until it changes, and a change is no question a reader asks while it reads
}

const std::vector<Call>& Calls::of(const std::string& subject) const {
  const auto known = of_.find(subject);
  if (known != of_.end()) return known->second;
  std::vector<Call> out;
  const model::Entity* holder = model_.find(subject);
  if (!holder) return of_[subject] = out;
  std::set<std::string> parameters;  // a call to one of these is made through what the caller is handed
  for (const auto& p : holder->params) parameters.insert(p.name);
  std::vector<Return> ends;
  for (const auto& sequence : behaviours(subject)) {
    std::vector<std::string> fragments;
    walk(sequence, fragments, parameters, {}, out, ends);
  }
  return of_[subject] = out;
}

const std::vector<Return>& Calls::returns(const std::string& subject) const {
  const auto known = returns_.find(subject);
  if (known != returns_.end()) return known->second;
  std::vector<Call> calls;
  std::vector<Return> out;
  const std::set<std::string> none;
  for (const auto& sequence : behaviours(subject)) {
    std::vector<std::string> fragments;
    walk(sequence, fragments, none, {}, calls, out);
  }
  return returns_[subject] = out;
}

std::string Calls::boxOf(const Call& call) const {
  const model::Entity* callee = model_.find(call.callee);
  if (!callee) return "";
  if (callee->kind == model::Kind::Method || callee->kind == model::Kind::Operation) return callee->scope;
  return callee->id;
}

void Calls::walk(const std::string& node, std::vector<std::string>& fragments, const std::set<std::string>& parameters,
                 const std::set<std::string>& caught, std::vector<Call>& out_calls, std::vector<Return>& out_returns) const {
  // the failures an attempt handles: its handlers, held in it beside the calls they guard, and every call below them
  // but the handlers' own (DS-675)
  std::set<std::string> handled = caught;
  const model::Entity* here = model_.find(node);
  if (here && here->field("kind") == "attempt")
    for (const auto& r : model_.index().relationsFromOfKind(node, "contains")) {
      const model::Entity* h = model_.find(r.to);
      if (h && h->field("kind") == "handler" && !h->field("failure").empty()) handled.insert(h->field("failure"));
    }
  for (const auto& r : model_.index().relationsFromOfKind(node, "contains")) {
    const model::Entity* e = model_.find(r.to);
    if (!e) continue;
    if (e->kind == model::Kind::Message) {
      const std::string op = e->field("op");
      if (e->field("return") == "true") {
        Return end;
        end.fails = e->field("fails");
        end.value = end.fails.empty() ? e->field("result") : "";
        for (auto f = fragments.rbegin(); f != fragments.rend() && end.scenario.empty(); ++f)
          if (*f != "[else]") end.scenario = f->size() > 2 && f->front() == '[' ? f->substr(1, f->size() - 2) : *f;
        out_returns.push_back(end);
        continue;
      }
      if (op.empty()) continue;
      const std::string to = e->field("to");
      Call call;
      call.message = e->id;
      call.through = parameters.count(to) ? to : "";
      call.written = to.empty() || to == "self" ? op : to + "." + op;
      call.fragments = fragments;
      call.result = e->field("result");
      call.caught = handled;
      const auto callee = model_.index().fromOfKind(e->id, "calls");
      if (!callee.empty()) call.callee = callee.front().to;
      // what it hands in: an argument that names a declared function, to the callee's parameter in its place (DS-691)
      const model::Entity* target = model_.find(call.callee);
      const model::Entity* caller = here;
      while (caller && caller->kind != model::Kind::Function && caller->kind != model::Kind::Method &&
             caller->kind != model::Kind::Operation)
        caller = model_.find(caller->scope);  // up from the sequence's frames to the function whose behaviour it is
      const std::string scope = caller ? caller->scope : "";
      for (std::size_t i = 0; target && i < e->args.size() && i < target->params.size(); ++i) {
        const std::string function = functionNamed(e->args[i], scope);
        if (!function.empty()) call.handed.push_back({function, target->params[i].name});
      }
      out_calls.push_back(call);
      continue;
    }
    const std::string fragment = fragmentOf(*e);
    if (!fragment.empty()) fragments.push_back(fragment);
    // a handler is outside its own attempt: what an attempt around that one handles still holds for it
    walk(e->id, fragments, parameters, e->field("kind") == "handler" ? caught : handled, out_calls, out_returns);
    if (!fragment.empty()) fragments.pop_back();
  }
}

std::string Calls::functionNamed(const std::string& name, const std::string& scope) const {
  const auto named = functions().find(name);
  if (named == functions().end()) return "";
  for (const auto& f : named->second)
    if (f.first == scope) return f.second;  // the caller's own module first
  return named->second.front().second;      // else the first the model states
}

const std::map<std::string, std::vector<std::pair<std::string, std::string>>>& Calls::functions() const {
  if (!indexed_) {
    for (const auto& pair : model_.entities()) {
      const model::Entity& e = pair.second;
      if (e.kind == model::Kind::Function && !e.expected) functions_[e.name].push_back({e.scope, e.id});
    }
    indexed_ = true;
  }
  return functions_;
}

std::string Calls::fragmentOf(const model::Entity& frame) const {
  const std::string kind = frame.field("kind");
  const std::string condition = frame.field("condition");
  const std::string scenario = frame.field("scenario");
  if (kind == "loop") return "loop " + condition;
  if (kind == "branch") {
    if (!scenario.empty()) return "[" + scenario + "]";
    if (frame.name == "else if") return condition.empty() ? "" : "[" + condition + "]";  // its own condition (DS-582)
    // a branch without a scenario reads as its fragment's condition when it is the first, as else after it
    const bool first = frame.id.size() > 4 && frame.id.compare(frame.id.size() - 4, 4, "::b0") == 0;
    const model::Entity* alt = first ? model_.find(frame.id.substr(0, frame.id.size() - 4)) : nullptr;  // `...::f1::b0` is f1's
    if (alt && !alt->field("condition").empty()) return "[" + alt->field("condition") + "]";
    return first ? "" : "[else]";
  }
  if (kind == "alt" || kind == "attempt") return "";  // its branches, or its handlers, say what each holds
  if (kind == "group") return "";                     // a name for a stretch, not a guard: every path runs it (DDEV-1697)
  if (kind == "handler" && scenario.empty()) return "[on " + frame.field("failure") + "]";
  if (!scenario.empty()) return "[" + scenario + "]";
  return condition.empty() ? "" : "[" + condition + "]";
}

}  // namespace query
}  // namespace ds
}  // namespace drift
