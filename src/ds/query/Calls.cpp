#include "drift/ds/query/Calls.hpp"

#include "drift/ds/model/Index.hpp"

namespace drift {
namespace ds {
namespace query {

std::vector<std::string> Calls::behaviours(const std::string& subject) const {
  std::vector<std::string> out;
  for (const auto& r : model_.index().toOfKind(subject, "behaviour-of")) {
    const model::Entity* sequence = model_.find(r.from);
    if (sequence && sequence->kind == model::Kind::Sequence) out.push_back(r.from);
  }
  return out;
}

std::vector<Call> Calls::of(const std::string& subject) const {
  std::vector<Call> out;
  const model::Entity* holder = model_.find(subject);
  if (!holder) return out;
  std::set<std::string> parameters;  // a call to one of these is made through what the caller is handed
  for (const auto& p : holder->params) parameters.insert(p.name);
  for (const auto& sequence : behaviours(subject)) {
    std::vector<std::string> fragments;
    walk(sequence, fragments, parameters, out);
  }
  return out;
}

std::string Calls::boxOf(const Call& call) const {
  const model::Entity* callee = model_.find(call.callee);
  if (!callee) return "";
  if (callee->kind == model::Kind::Method || callee->kind == model::Kind::Operation) return callee->scope;
  return callee->id;
}

void Calls::walk(const std::string& node, std::vector<std::string>& fragments, const std::set<std::string>& parameters,
                 std::vector<Call>& out) const {
  for (const auto& r : model_.index().fromOfKind(node, "contains")) {
    const model::Entity* e = model_.find(r.to);
    if (!e) continue;
    if (e->kind == model::Kind::Message) {
      const std::string op = e->field("op");
      if (e->field("return") == "true" || op.empty()) continue;
      const std::string to = e->field("to");
      Call call;
      call.message = e->id;
      call.through = parameters.count(to) ? to : "";
      call.written = to.empty() || to == "self" ? op : to + "." + op;
      call.fragments = fragments;
      const auto callee = model_.index().fromOfKind(e->id, "calls");
      if (!callee.empty()) call.callee = callee.front().to;
      out.push_back(call);
      continue;
    }
    const std::string fragment = fragmentOf(*e);
    if (!fragment.empty()) fragments.push_back(fragment);
    walk(e->id, fragments, parameters, out);
    if (!fragment.empty()) fragments.pop_back();
  }
}

std::string Calls::fragmentOf(const model::Entity& frame) const {
  const std::string kind = frame.field("kind");
  const std::string condition = frame.field("condition");
  const std::string scenario = frame.field("scenario");
  if (kind == "loop") return "loop " + condition;
  if (kind == "branch") {
    if (!scenario.empty()) return "[" + scenario + "]";
    // a branch without a scenario reads as its fragment's condition when it is the first, as else after it
    const bool first = frame.id.size() > 4 && frame.id.compare(frame.id.size() - 4, 4, "::b0") == 0;
    const model::Entity* alt = first ? model_.find(frame.id.substr(0, frame.id.size() - 4)) : nullptr;  // `...::f1::b0` is f1's
    if (alt && !alt->field("condition").empty()) return "[" + alt->field("condition") + "]";
    return first ? "" : "[else]";
  }
  if (kind == "alt" || kind == "attempt") return "";  // its branches, or its handlers, say what each holds
  if (!scenario.empty()) return "[" + scenario + "]";
  return condition.empty() ? "" : "[" + condition + "]";
}

}  // namespace query
}  // namespace ds
}  // namespace drift
