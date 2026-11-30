#include "drift/ds/query/Callers.hpp"

#include <algorithm>

#include "drift/ds/query/CallTree.hpp"

namespace drift {
namespace ds {
namespace query {

Callers::Callers(const model::Model& model) : model_(model) {
  const Calls calls(model);
  for (const auto& pair : model.entities()) {
    const model::Kind k = pair.second.kind;
    if (k != model::Kind::Function && k != model::Kind::Method && k != model::Kind::Operation) continue;
    for (const Call& call : calls.of(pair.first))
      if (!call.callee.empty()) into_[call.callee].push_back({pair.first, call});
  }
}

const std::vector<CallSite>& Callers::of(const std::string& callee) const {
  const auto at = into_.find(callee);
  return at == into_.end() ? none_ : at->second;
}

bool Callers::entry(const std::string& function) const {
  const model::Entity* e = model_.find(function);
  return e && !e->expected && e->field("visibility") != "-" && of(function).empty();
}

std::vector<Stack> Callers::stacks(const std::string& target, std::size_t limit, std::size_t& more) const {
  std::vector<Stack> out;
  more = 0;
  Stack start;
  start.frames.push_back(target);
  climb(start, limit, out, more);
  return out;
}

void Callers::climb(Stack stack, std::size_t limit, std::vector<Stack>& out, std::size_t& more) const {
  const std::vector<CallSite>& sites = of(stack.frames.back());
  if (sites.empty()) {  // nothing calls it: the stack starts here
    if (out.size() < limit)
      out.push_back(stack);
    else
      ++more;
    return;
  }
  for (const CallSite& site : sites) {
    Stack next = stack;
    next.sites.push_back(CallTree::labelOf(site.call.fragments));
    next.frames.push_back(site.caller);
    if (std::find(stack.frames.begin(), stack.frames.end(), site.caller) != stack.frames.end()) {
      next.recursion = true;  // it turns back on itself: the path ends at the caller already in it
      if (out.size() < limit)
        out.push_back(next);
      else
        ++more;
      continue;
    }
    climb(next, limit, out, more);
  }
}

}  // namespace query
}  // namespace ds
}  // namespace drift
