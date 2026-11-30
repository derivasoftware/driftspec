#include "drift/ds/query/CallTree.hpp"

#include <algorithm>

namespace drift {
namespace ds {
namespace query {

CallNode CallTree::of(const std::string& subject, int levels) const {
  CallNode root;
  root.id = subject;  // drawn once: its identity alone
  root.callee = subject;
  const model::Entity* e = model_.find(subject);
  root.written = e ? e->name : subject;
  std::vector<std::string> path;
  return grow(root, path, levels);
}

std::string CallTree::labelOf(const std::vector<std::string>& fragments) {
  bool looped = false;
  std::string branch;
  for (const auto& f : fragments) {
    if (f.rfind("loop ", 0) == 0)
      looped = true;
    else if (f != "[else]")
      branch = f;
  }
  if (branch.empty() && !fragments.empty() && fragments.back() == "[else]") branch = "[else]";
  return std::string(looped ? "⟳" : "") + (looped && !branch.empty() ? " " : "") + branch;
}

CallNode CallTree::grow(CallNode node, std::vector<std::string>& path, int levels) const {
  const model::Entity* callee = model_.find(node.callee);
  if (!callee || !node.through.empty()) return node;  // undeclared, or a contract: what it does is someone else's
  if (std::find(path.begin(), path.end(), node.callee) != path.end()) {
    node.recursion = true;
    return node;
  }
  node.exits = starts(node.callee);
  if (levels <= 0) return node;
  path.push_back(node.callee);
  // the names its behaviours return: an exit of a call bound to one of them passes up through it
  std::vector<std::string> returned;
  for (const Return& r : calls_.returns(node.callee))
    if (!r.value.empty()) returned.push_back(r.value);
  for (const Call& call : calls_.of(node.callee)) {
    CallNode child;
    child.path = node.path.empty() ? call.message : node.path + "/" + call.message;
    child.id = call.callee + "|" + child.path;
    child.callee = call.callee;
    child.written = call.written;
    child.through = call.through;
    child.label = labelOf(call.fragments);
    for (const auto& f : call.fragments)
      if (f.rfind("loop ", 0) == 0 && std::find(node.loops.begin(), node.loops.end(), f.substr(5)) == node.loops.end())
        node.loops.push_back(f.substr(5));
    child = grow(child, path, levels - 1);
    const bool passesValue = !call.result.empty() && std::find(returned.begin(), returned.end(), call.result) != returned.end();
    for (const Exit& exit : child.exits) {
      const bool passes = exit.fails.empty() ? passesValue : call.caught.count(exit.fails) == 0;
      if (!passes) continue;
      Exit up = exit;
      if (up.from.empty()) up.from = child.written;
      const bool said = std::any_of(node.exits.begin(), node.exits.end(), [&](const Exit& e) {
        return e.scenario == up.scenario && e.value == up.value && e.fails == up.fails && e.from == up.from;
      });  // one exit reaching it by two calls is said once
      if (!said) node.exits.push_back(up);
    }
    node.children.push_back(child);
  }
  path.pop_back();
  return node;
}

std::vector<Exit> CallTree::starts(const std::string& subject) const {
  std::vector<Exit> out;
  for (const Return& r : calls_.returns(subject)) {
    if (r.fails.empty() && r.scenario.empty()) continue;  // a plain return ends no scenario: it is the result
    Exit exit;
    exit.scenario = r.scenario;
    exit.value = r.value;
    exit.fails = r.fails;
    out.push_back(exit);
  }
  return out;
}

}  // namespace query
}  // namespace ds
}  // namespace drift
