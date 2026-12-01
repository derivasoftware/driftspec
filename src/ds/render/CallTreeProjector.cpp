#include "drift/ds/render/CallTreeProjector.hpp"

#include <memory>

#include "drift/ds/query/Filter.hpp"

namespace drift {
namespace ds {
namespace render {

drift::core::render::IrDocument CallTreeProjector::project(const model::Entity& diagram) const {
  const auto filter = query::FilterFactory::of(metamodel_, diagram);
  const auto* tree = dynamic_cast<const query::CallTreeFilter*>(filter.get());
  drift::core::render::IrDocument out;
  if (!tree) return out;
  const query::CallTree calls(model_);
  for (const auto& root : tree->roots(model_)) draw(calls.of(root, tree->levels()), out);
  return out;
}

void CallTreeProjector::draw(const query::CallNode& node, drift::core::render::IrDocument& out) const {
  drift::core::render::IrNode box;
  box.id = node.id;
  box.kind = "box";
  box.label = node.written;
  const model::Entity* callee = model_.find(node.callee);
  box.classifier = "function";  // every call is a call of a function: declared, undeclared or handed in
  if (!callee) {
    box.stereotype = "not in the design";
  } else if (!node.through.empty()) {
    box.stereotype = "through " + node.through;  // a contract: what runs is what the caller is handed
    box.title = callee->id;
  } else {
    box.title = callee->id;
    if (node.recursion) box.stereotype = "↺ recursion";
  }
  // where the call sits in its caller is said in its own box, not on the arrow: many calls leave one box, and their
  // labels met over the arrows (DS-693)
  std::vector<std::string> where, loops, exits;
  if (!node.label.empty()) where.push_back("at " + node.label);
  for (const auto& loop : node.loops) loops.push_back("⟳ " + loop);  // said once here, ⟳ on each call in it
  for (const query::Exit& exit : node.exits) exits.push_back(lineOf(exit));
  for (const auto* lines : {&where, &loops, &exits}) {
    if (lines->empty()) continue;
    box.sections.push_back(*lines);
    box.sectionKinds.push_back("attributes");
  }
  out.nodes.push_back(box);
  for (const auto& child : node.children) {
    out.edges.push_back(drift::core::render::IrEdge::between(node.id, child.id, "call"));
    draw(child, out);
  }
}

std::string CallTreeProjector::lineOf(const query::Exit& exit) {
  std::string line = exit.from.empty() ? "✖ " : "↑ ";
  line += exit.scenario.empty() ? "" : exit.scenario + " → ";
  line += exit.fails.empty() ? "return " + exit.value : "fails " + exit.fails;
  if (!exit.from.empty()) line += " (from " + exit.from + ")";
  return line;
}

}  // namespace render
}  // namespace ds
}  // namespace drift
