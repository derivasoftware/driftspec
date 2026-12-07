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
  ExitFlow flow(Calls::over(model_));  // how a function can end does not depend on how deep it is drawn (DIA-06); the
                                       // model's calls, shared by every tree drawn from it (DS-926)
  flow.follow(subject);
  return grow(root, path, levels, flow);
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

CallNode CallTree::grow(CallNode node, std::vector<std::string>& path, int levels, const ExitFlow& flow) const {
  const model::Entity* callee = model_.find(node.callee);
  if (!callee || !node.through.empty()) return node;  // undeclared, or a contract: what it does is someone else's
  if (std::find(path.begin(), path.end(), node.callee) != path.end()) {
    node.recursion = true;
    return node;
  }
  node.exits = flow.of(node.callee);
  if (levels <= 0) return node;
  path.push_back(node.callee);
  for (const Call& call : Calls::over(model_).of(node.callee)) {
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
    node.children.push_back(grow(child, path, levels - 1, flow));
  }
  path.pop_back();
  return node;
}

}  // namespace query
}  // namespace ds
}  // namespace drift
