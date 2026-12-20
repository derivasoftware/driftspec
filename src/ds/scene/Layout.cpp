#include "drift/ds/scene/Layout.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <string_view>

#include "drift/core/layout/EngineFactory.hpp"
#include "drift/ds/scene/Projection.hpp"

namespace drift {
namespace ds {
namespace scene {

Layout::Layout(const model::Model& model, const model::Metamodel& metamodel) : model_(model), metamodel_(metamodel) {}

// The model is projected and packed twice, once per variant; the full one's order is kept, the lean one fills its
// shelves no wider than the full one came out, so hiding private members never widens a box, only shortens it, and
// every node that has a lean place gets it. The document carries each node's measures and ds's placement profile
// besides, so driftcore places the same boxes from them (DS-1346).
drift::core::scene::SceneDocument Layout::place() const {
  const std::unique_ptr<drift::core::layout::IEngine> engine = drift::core::layout::EngineFactory::packing();
  const Projection full(model_, metamodel_, false);
  drift::core::layout::Graph fullGraph;
  fullGraph.root = &full.root();
  const drift::core::layout::Placement fullPlaced = engine->place(fullGraph);
  const Projection lean(model_, metamodel_, true);
  drift::core::layout::Graph leanGraph;
  leanGraph.root = &lean.root();
  leanGraph.widths = fullPlaced.widths;
  leanGraph.following = true;
  const drift::core::layout::Placement leanPlaced = engine->place(leanGraph);
  // the lean frames by identity: the lean projection numbers its frames apart from the full one, having fewer rows
  std::map<std::string_view, std::size_t> leanNumber;
  std::size_t leanNext = 0;
  std::function<void(const drift::core::layout::Frame&)> numberLean = [&](const drift::core::layout::Frame& f) {
    leanNumber[f.id] = leanNext++;
    for (const drift::core::layout::Frame& k : f.kids) numberLean(k);
    for (const drift::core::layout::Frame& p : f.ports) numberLean(p);
  };
  numberLean(lean.root());
  const auto at = [](const drift::core::layout::Placement& placed, std::size_t number) {
    return number < placed.boxes.size() ? placed.boxes[number] : drift::core::layout::Box{};
  };
  // every frame's box by its identity: the engine numbers the frames in the order the graph is read (the root is 0)
  std::map<std::string_view, drift::core::layout::Box> fullBox;
  std::size_t fullNext = 0;
  std::function<void(const drift::core::layout::Frame&)> numberFull = [&](const drift::core::layout::Frame& f) {
    fullBox[f.id] = at(fullPlaced, fullNext++);
    for (const drift::core::layout::Frame& k : f.kids) numberFull(k);
    for (const drift::core::layout::Frame& p : f.ports) numberFull(p);
  };
  numberFull(full.root());
  drift::core::scene::SceneDocument doc;
  // nodes in ds's order of reading, each before its children, with their measures and ds's profile: driftcore's
  // placer places them from these (DS-1346); the boxes placed here stay beside them until the core alone places
  for (const std::string& id : full.reading()) {
    drift::core::scene::Node node = full.nodes().at(id);
    const auto box = fullBox.find(id);
    node.full = box == fullBox.end() ? drift::core::layout::Box{} : box->second;
    if (lean.nodes().count(id)) {
      node.lean = true;
      const auto l = leanNumber.find(id);
      node.leanBox = l == leanNumber.end() ? drift::core::layout::Box{} : at(leanPlaced, l->second);
    }
    doc.nodes.push_back(std::move(node));
  }
  doc.placement = Projection::profile();
  doc.world = bounds(doc.nodes, false);
  doc.leanWorld = bounds(doc.nodes, true);
  return doc;
}

drift::core::layout::Box Layout::bounds(const std::vector<drift::core::scene::Node>& nodes, bool lean) {
  bool any = false;
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  for (const auto& n : nodes) {
    if (lean && !n.lean) continue;
    const drift::core::layout::Box& b = lean ? n.leanBox : n.full;
    if (!any) {
      x0 = b.x, y0 = b.y, x1 = b.x + b.w, y1 = b.y + b.h, any = true;
      continue;
    }
    x0 = std::min(x0, b.x), y0 = std::min(y0, b.y), x1 = std::max(x1, b.x + b.w), y1 = std::max(y1, b.y + b.h);
  }
  return {x0, y0, x1 - x0, y1 - y0};
}

}  // namespace scene
}  // namespace ds
}  // namespace drift
