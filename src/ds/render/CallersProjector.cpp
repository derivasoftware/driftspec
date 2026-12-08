#include "drift/ds/render/CallersProjector.hpp"

#include <algorithm>
#include <map>
#include <set>

#include "drift/core/text/Text.hpp"
#include "drift/ds/query/CallTree.hpp"
#include "drift/ds/query/Filter.hpp"

namespace drift {
namespace ds {
namespace render {

namespace {
constexpr std::size_t kStacks = 24;  // more ways than a reader follows one by one: the rest are counted, not drawn
}

drift::core::render::IrDocument CallersProjector::project(const model::Entity& diagram) const {
  const query::CallersFilter filter(drift::core::text::splitTrimmed(diagram.field("include"), ','));
  const std::vector<std::string> targets = filter.targets(model_);
  const query::Callers& callers = query::Callers::over(model_);
  const std::vector<std::string> show = drift::core::text::splitTrimmed(diagram.field("show"), ',');
  return std::find(show.begin(), show.end(), "stacks") != show.end() ? stacks(targets, callers) : tree(targets, callers);
}

drift::core::render::IrDocument CallersProjector::tree(const std::vector<std::string>& targets, const query::Callers& callers) const {
  drift::core::render::IrDocument out;
  // the functions that reach a target, walked up once, and each caller and callee with every place the call sits
  std::vector<std::string> order;
  std::set<std::string> seen;
  std::map<std::pair<std::string, std::string>, std::vector<std::string>> sites;
  std::vector<std::string> open(targets.rbegin(), targets.rend());
  while (!open.empty()) {
    const std::string at = open.back();
    open.pop_back();
    if (!seen.insert(at).second) continue;
    order.push_back(at);
    for (const query::CallSite& site : callers.of(at)) {
      std::string label = query::CallTree::labelOf(site.call.fragments);
      if (!site.call.through.empty()) label = "via " + site.call.through + (label.empty() ? "" : " · " + label);
      if (!site.handedBy.empty()) label += " · handed in by " + nameOf(site.handedBy);
      auto& said = sites[{site.caller, at}];
      if (std::find(said.begin(), said.end(), label) == said.end()) said.push_back(label);
      open.push_back(site.caller);
    }
  }
  // who reaches whom upwards, to tell an arrow that closes a cycle: read once for the drawing, not walked again for
  // each arrow (DS-943)
  const std::map<std::string, std::size_t> cycle = cyclesOf(order, callers);
  for (const auto& id : order) {
    drift::core::render::IrNode box;
    box.id = id;
    box.kind = "box";
    box.classifier = "function";
    box.label = nameOf(id);
    box.stereotype = roleOf(id, targets, callers);
    box.title = id;
    out.nodes.push_back(box);
  }
  for (const auto& [pair, labels] : sites) {
    std::string label;
    for (const auto& l : labels) label += (label.empty() ? "" : " | ") + l;
    // the callee is also among the caller's own callers: the call closes a cycle
    if (pair.first == pair.second || cycle.at(pair.first) == cycle.at(pair.second))
      label = "↺" + std::string(label.empty() ? "" : " ") + label;
    drift::core::render::IrEdge edge = drift::core::render::IrEdge::between(pair.first, pair.second, "call");
    edge.label = label;
    out.edges.push_back(edge);
  }
  return out;
}

std::map<std::string, std::size_t> CallersProjector::cyclesOf(const std::vector<std::string>& order, const query::Callers& callers) {
  // Tarjan's walk, without recursion: each function is numbered as it is first reached, and keeps the lowest number it
  // reaches back to while it is still on the stack; the one whose two numbers agree closes a component, everything
  // above it on the stack. Every caller of a function in `order` is in it too: the reach is walked up whole
  std::map<std::string, std::size_t> component, number, low;
  std::set<std::string> onStack;
  std::vector<std::string> stack;
  std::size_t next = 0, components = 0;
  struct Frame {
    std::string at;
    std::vector<std::string> up;  // its callers, as Callers gives them
    std::size_t i = 0;
  };
  for (const std::string& root : order) {
    if (number.count(root)) continue;
    std::vector<Frame> walk;
    const auto enter = [&](const std::string& id) {
      number[id] = low[id] = next++;
      stack.push_back(id);
      onStack.insert(id);
      Frame frame{id, {}, 0};
      for (const query::CallSite& site : callers.of(id)) frame.up.push_back(site.caller);
      walk.push_back(std::move(frame));
    };
    enter(root);
    while (!walk.empty()) {
      Frame& frame = walk.back();
      if (frame.i < frame.up.size()) {
        const std::string up = frame.up[frame.i++];
        if (!number.count(up)) {
          enter(up);
        } else if (onStack.count(up)) {
          low[frame.at] = std::min(low[frame.at], number[up]);
        }
        continue;
      }
      const std::string at = frame.at;
      walk.pop_back();
      if (!walk.empty()) low[walk.back().at] = std::min(low[walk.back().at], low[at]);
      if (low[at] != number[at]) continue;
      for (std::string id; id != at;) {
        id = stack.back();
        stack.pop_back();
        onStack.erase(id);
        component[id] = components;
      }
      ++components;
    }
  }
  return component;
}

drift::core::render::IrDocument CallersProjector::stacks(const std::vector<std::string>& targets, const query::Callers& callers) const {
  drift::core::render::IrDocument out;
  std::size_t number = 0, left = 0;
  for (const auto& target : targets) {
    std::size_t more = 0;
    for (const query::Stack& stack : callers.stacks(target, kStacks - std::min(kStacks, number), more)) {
      ++number;
      const std::string column = "stack " + std::to_string(number);
      drift::core::render::IrNode container;
      container.id = column;
      container.kind = "container";
      container.classifier = "namespace";
      container.label = column + (stack.recursion ? " · ↺ back to " : " · from ") + nameOf(stack.frames.back());
      out.nodes.push_back(container);
      for (std::size_t k = 0; k < stack.frames.size(); ++k) {
        drift::core::render::IrNode frame;
        frame.id = stack.frames[k] + "|" + column + "/" + std::to_string(k);  // lit by identity, unique by its place
        frame.kind = "box";
        frame.classifier = "function";
        frame.parent = column;
        frame.label = "#" + std::to_string(k) + " " + nameOf(stack.frames[k]);
        frame.title = stack.frames[k];
        const bool last = k + 1 == stack.frames.size();
        frame.stereotype = last && stack.recursion ? "↺ already in the stack" : roleOf(stack.frames[k], targets, callers);
        if (k > 0) {  // where its call to the frame above sits
          const std::string& site = stack.sites[k - 1];
          frame.sections = {{site.empty() ? "calls #" + std::to_string(k - 1) : "calls #" + std::to_string(k - 1) + " " + site}};
          frame.sectionKinds = {"attributes"};
          drift::core::render::IrEdge edge =
              drift::core::render::IrEdge::between(frame.id, stack.frames[k - 1] + "|" + column + "/" + std::to_string(k - 1), "frame");
          out.edges.push_back(edge);
        }
        out.nodes.push_back(frame);
      }
    }
    left += more;
  }
  if (left > 0) out.notice = std::to_string(left) + " more ways not drawn: the first " + std::to_string(number) + " are";
  return out;
}

std::string CallersProjector::nameOf(const std::string& id) const {
  const model::Entity* e = model_.find(id);
  if (!e) return id;
  if (e->kind == model::Kind::Method || e->kind == model::Kind::Operation) {
    const model::Entity* holder = model_.find(e->scope);
    if (holder) return holder->name + "::" + e->name;
  }
  return e->name;
}

std::string CallersProjector::roleOf(const std::string& id, const std::vector<std::string>& targets, const query::Callers& callers) const {
  if (std::find(targets.begin(), targets.end(), id) != targets.end()) return "target";
  if (callers.entry(id)) return "entry";
  const model::Entity* e = model_.find(id);
  return e && e->field("visibility") != "-" ? "public" : "";
}

}  // namespace render
}  // namespace ds
}  // namespace drift
