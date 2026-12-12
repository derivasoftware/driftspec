#ifndef DRIFTSPEC_SCENE_LAYOUT_HPP
#define DRIFTSPEC_SCENE_LAYOUT_HPP

#include <vector>

#include "drift/core/scene/SceneDocument.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace scene {

/// Where every box goes (REQ-00069-2): each package, module, interface, unit and row placed inside
/// its parent, once, with and without private members; the base document the layers draw over.
class Layout {
 public:
  /// Places the boxes of `model`, written in `metamodel`, which names the kind of each (DS-351).
  Layout(const model::Model& model, const model::Metamodel& metamodel);
  drift::core::scene::SceneDocument place() const;

 private:
  /// The rectangle that holds every node, or every node with a lean place.
  static drift::core::layout::Box bounds(const std::vector<drift::core::scene::Node>& nodes, bool lean);

  const model::Model& model_;
  const model::Metamodel& metamodel_;
};

}  // namespace scene
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_SCENE_LAYOUT_HPP
