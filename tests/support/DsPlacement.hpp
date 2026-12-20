#ifndef DRIFTSPEC_TESTS_SUPPORT_DSPLACEMENT_HPP
#define DRIFTSPEC_TESTS_SUPPORT_DSPLACEMENT_HPP

#include <functional>
#include <map>
#include <string>

#include "drift/core/layout/EngineFactory.hpp"
#include "drift/core/layout/Graph.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/scene/Projection.hpp"

namespace drift {
namespace ds {
namespace testing {

/// Where ds placed every box before the core alone placed the scene (DS-1348): the projection packed by the layout's
/// packing engine, every member drawn, then private members left out following it, so its shelves come out no wider.
/// The tests hold the core's placement to it, box by box: the acceptance of DS-1333's proposal, kept.
class DsPlacement {
 public:
  DsPlacement(const model::Model& model, const model::Metamodel& metamodel) {
    const auto engine = drift::core::layout::EngineFactory::packing();
    const scene::Projection full(model, metamodel, false);
    drift::core::layout::Graph fullGraph;
    fullGraph.root = &full.root();
    const drift::core::layout::Placement fullPlaced = engine->place(fullGraph);
    full_ = byId(full.root(), fullPlaced);
    const scene::Projection lean(model, metamodel, true);
    drift::core::layout::Graph leanGraph;
    leanGraph.root = &lean.root();
    leanGraph.widths = fullPlaced.widths;
    leanGraph.following = true;
    lean_ = byId(lean.root(), engine->place(leanGraph));
    for (auto it = lean_.begin(); it != lean_.end();)  // only what the scene draws: a frame that only groups has no node
      it = lean.nodes().count(it->first) ? std::next(it) : lean_.erase(it);
  }

  /// Each node's box with every member drawn, by identity.
  const std::map<std::string, drift::core::layout::Box>& full() const { return full_; }
  /// Each node's box with private members hidden, by identity; a node left out then has none.
  const std::map<std::string, drift::core::layout::Box>& lean() const { return lean_; }

 private:
  /// The boxes of a placement by the identities of their frames, which the engine numbers in the order the graph is
  /// read: the root first, then each frame followed by its kids and its ports.
  static std::map<std::string, drift::core::layout::Box> byId(const drift::core::layout::Frame& root,
                                                              const drift::core::layout::Placement& placed) {
    std::map<std::string, drift::core::layout::Box> out;
    std::size_t n = 0;
    std::function<void(const drift::core::layout::Frame&)> walk = [&](const drift::core::layout::Frame& f) {
      out[f.id] = n < placed.boxes.size() ? placed.boxes[n] : drift::core::layout::Box{};
      ++n;
      for (const drift::core::layout::Frame& k : f.kids) walk(k);
      for (const drift::core::layout::Frame& p : f.ports) walk(p);
    };
    walk(root);
    return out;
  }

  std::map<std::string, drift::core::layout::Box> full_;
  std::map<std::string, drift::core::layout::Box> lean_;
};

}  // namespace testing
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_TESTS_SUPPORT_DSPLACEMENT_HPP
