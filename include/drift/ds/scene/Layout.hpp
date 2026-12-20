#ifndef DRIFTSPEC_SCENE_LAYOUT_HPP
#define DRIFTSPEC_SCENE_LAYOUT_HPP

#include <vector>

#include "drift/core/scene/SceneDocument.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace scene {

/// The base document the layers draw over (REQ-00069-2): each package, module, interface, unit and row with its
/// measures, in ds's order of reading, and ds's placement profile; driftcore places every box from them, with and
/// without private members (REQ-01730-2). ds places none (DS-1348).
class Layout {
 public:
  /// The scene of `model`, written in `metamodel`, which names the kind of each (DS-351).
  Layout(const model::Model& model, const model::Metamodel& metamodel);
  drift::core::scene::SceneDocument place() const;

 private:
  const model::Model& model_;
  const model::Metamodel& metamodel_;
};

}  // namespace scene
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_SCENE_LAYOUT_HPP
