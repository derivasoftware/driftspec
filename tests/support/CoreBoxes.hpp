#ifndef DRIFTSPEC_TESTS_SUPPORT_COREBOXES_HPP
#define DRIFTSPEC_TESTS_SUPPORT_COREBOXES_HPP

#include <map>
#include <string>

#include "drift/core/scene/Placer.hpp"
#include "drift/core/scene/SceneDocument.hpp"

namespace drift {
namespace ds {
namespace testing {

/// A scene's boxes as driftcore places them from its measures and ds's profile (DS-1348), as the scene is written:
/// every member drawn, then private members hidden following it. By identity; a node hidden then has no lean box.
class CoreBoxes {
 public:
  explicit CoreBoxes(const drift::core::scene::SceneDocument& doc) {
    const drift::core::scene::Placer placer(doc, doc.placement);
    const drift::core::scene::PlacedScene full = placer.place({});
    const drift::core::scene::PlacedScene lean = placer.place({{"*", "hide-private", "yes"}}, &full.widths);
    for (std::size_t i = 0; i < doc.nodes.size(); ++i) {
      full_[doc.nodes[i].id] = full.boxes[i];
      if (lean.shown[i]) lean_[doc.nodes[i].id] = lean.boxes[i];
    }
    world_ = full.world;
    leanWorld_ = lean.world;
  }

  /// A node's box with every member drawn.
  const drift::core::layout::Box& full(const std::string& id) const { return full_.at(id); }
  /// Whether a node keeps a box with private members hidden, and that box.
  bool hasLean(const std::string& id) const { return lean_.count(id) > 0; }
  const drift::core::layout::Box& lean(const std::string& id) const { return lean_.at(id); }
  const drift::core::layout::Box& world() const { return world_; }
  const drift::core::layout::Box& leanWorld() const { return leanWorld_; }

 private:
  std::map<std::string, drift::core::layout::Box> full_;
  std::map<std::string, drift::core::layout::Box> lean_;
  drift::core::layout::Box world_;
  drift::core::layout::Box leanWorld_;
};

}  // namespace testing
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_TESTS_SUPPORT_COREBOXES_HPP
