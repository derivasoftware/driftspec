#include "drift/ds/render/CallsProjector.hpp"

#include <set>
#include <vector>

#include "drift/core/text/Text.hpp"
#include "drift/ds/model/Index.hpp"
#include "drift/ds/query/Calls.hpp"
#include "drift/ds/query/ClassBoxes.hpp"
#include "drift/ds/query/Filter.hpp"

namespace drift {
namespace ds {
namespace render {

drift::core::render::IrDocument CallsProjector::project(const model::Entity& diagram) const {
  const query::CallsFilter filter(drift::core::text::splitTrimmed(diagram.field("include"), ','));
  const std::set<std::string> boxes = filter.boxes(model_);
  const std::set<std::string> callers = filter.callers(model_);
  const std::set<std::string> containers = query::ClassBoxes::containers(model_, boxes);
  const model::Index index = model_.index();
  const query::Calls& calls = query::Calls::over(model_);
  // what holds a box in the drawing: the nearest container the drawing has, up the model's tree
  const auto parentOf = [&](const std::string& id) {
    for (const auto& holder : index.holders(id))
      if (containers.count(holder)) return holder;
    return std::string();
  };

  drift::core::render::IrDocument out;
  for (const auto& id : containers) {
    const model::Entity& m = *model_.find(id);
    drift::core::render::IrNode node;
    node.id = id;
    node.kind = "container";
    node.label = m.name;
    node.classifier = m.kind == model::Kind::Package ? "package" : "namespace";
    node.parent = parentOf(id);
    out.nodes.push_back(node);
  }

  std::set<std::string> drawn;  // one arrow per caller, callee and way of calling
  for (const auto& id : boxes) {
    const model::Entity& e = *model_.find(id);
    drift::core::render::IrNode node;
    node.id = id;
    node.kind = "box";
    node.label = e.name;
    node.parent = parentOf(id);
    if (e.kind == model::Kind::Function) {
      // a call graph reads by names: the signature is what the box says when pointed at, and private is said
      node.classifier = "function";
      node.title = signatureOf(e);
      if (e.field("visibility") == "-") node.stereotype = "private";
    } else {  // the holder of a method or an operation called: a contract, drawn by its name
      node.classifier = e.kind == model::Kind::Interface ? "interface" : e.has("dataclass") ? "dataclass" : "class";
    }
    if (!callers.count(id)) {
      out.nodes.push_back(node);
      continue;
    }
    // what it calls that the design does not declare is listed in its box, in the order first called
    std::vector<std::string> outside;
    for (const query::Call& call : calls.of(id)) {
      const std::string to = calls.boxOf(call);
      if (to.empty() || !boxes.count(to)) {
        bool seen = false;
        for (const auto& name : outside) seen = seen || name == call.written;
        if (!seen) outside.push_back(call.written);
        continue;
      }
      const std::string kind = call.through.empty() ? "call" : "dependency";  // a call through a parameter is dashed
      const model::Entity* callee = model_.find(call.callee);
      const std::string label = !call.through.empty() ? call.through : (callee && to != call.callee ? callee->name : "");
      // inside a box nothing is drawn; a function that calls itself is no inside of it (DS-845)
      if ((to == id && call.callee != id) || !drawn.insert(id + "|" + to + "|" + kind + "|" + label).second) continue;
      drift::core::render::IrEdge edge = drift::core::render::IrEdge::between(id, to, kind);
      edge.label = label;
      out.edges.push_back(edge);
    }
    // what it hands in as an argument it uses, though it does not call it: dashed, saying as what (DS-691)
    for (const query::Call& call : calls.of(id))
      for (const query::Handed& handed : call.handed) {
        const std::string label = "passes as " + handed.parameter;
        if (!boxes.count(handed.function) || !drawn.insert(id + "|" + handed.function + "|dependency|" + label).second) continue;
        drift::core::render::IrEdge edge = drift::core::render::IrEdge::between(id, handed.function, "dependency");
        edge.label = label;
        out.edges.push_back(edge);
      }
    if (!outside.empty()) {
      std::string line = "calls ";
      for (std::size_t i = 0; i < outside.size(); ++i) line += (i ? ", " : "") + outside[i];
      node.sections.push_back({line});
      node.sectionKinds.push_back("attributes");  // a plain line of the box, as a member is written
    }
    out.nodes.push_back(node);
  }
  return out;
}

std::string CallsProjector::signatureOf(const model::Entity& function) {
  std::string line = function.field("visibility");
  if (!line.empty()) line += " ";
  line += function.name + "(" + function.field("params") + ")";
  const std::string returns = function.field("returns");
  if (!returns.empty()) line += " -> " + returns;
  return line;
}

}  // namespace render
}  // namespace ds
}  // namespace drift
