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
    for (const Call& call : calls.of(pair.first)) {
      if (call.callee.empty()) continue;
      into_[call.callee].push_back({pair.first, call, ""});
      // a function handed in as an argument is reached through the calls the callee makes through that parameter,
      // and only on the way that handed it in (ini_parse_string_length hands ini_reader_string to ini_parse_stream
      // as reader, and ini_parse_stream calls reader)
      const model::Entity* message = model.find(call.message);
      const model::Entity* callee = model.find(call.callee);
      if (!message || !callee) continue;
      for (std::size_t i = 0; i < message->args.size() && i < callee->params.size(); ++i) {
        const std::string handed = functionNamed(message->args[i], pair.second.scope);
        if (handed.empty()) continue;
        for (const Call& through : calls.of(call.callee))
          if (through.through == callee->params[i].name) into_[handed].push_back({call.callee, through, pair.first});
      }
    }
  }
}

std::string Callers::functionNamed(const std::string& name, const std::string& scope) const {
  std::string found;
  for (const auto& pair : model_.entities()) {
    const model::Entity& e = pair.second;
    if (e.kind != model::Kind::Function || e.expected || e.name != name) continue;
    if (e.scope == scope) return e.id;  // the caller's own module first
    found = found.empty() ? e.id : found;
  }
  return found;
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
  climb(start, "", limit, out, more);
  return out;
}

void Callers::climb(Stack stack, const std::string& only, std::size_t limit, std::vector<Stack>& out, std::size_t& more) const {
  std::vector<const CallSite*> sites;
  for (const CallSite& site : of(stack.frames.back()))
    if (only.empty() || site.caller == only) sites.push_back(&site);
  if (sites.empty()) {  // nothing calls it: the stack starts here
    if (out.size() < limit)
      out.push_back(stack);
    else
      ++more;
    return;
  }
  for (const CallSite* site : sites) {
    Stack next = stack;
    const std::string label = CallTree::labelOf(site->call.fragments);
    next.sites.push_back(site->call.through.empty() ? label : "via " + site->call.through + (label.empty() ? "" : " · " + label));
    next.frames.push_back(site->caller);
    if (std::find(stack.frames.begin(), stack.frames.end(), site->caller) != stack.frames.end()) {
      next.recursion = true;  // it turns back on itself: the path ends at the caller already in it
      if (out.size() < limit)
        out.push_back(next);
      else
        ++more;
      continue;
    }
    climb(next, site->handedBy, limit, out, more);
  }
}

}  // namespace query
}  // namespace ds
}  // namespace drift
