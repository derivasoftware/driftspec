#ifndef DRIFTSPEC_SCENE_SCENEWORDS_HPP
#define DRIFTSPEC_SCENE_SCENEWORDS_HPP

#include <vector>

#include "drift/core/scene/SceneDocument.hpp"
#include "drift/core/scene/SceneKind.hpp"
#include "drift/core/scene/SceneTag.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace scene {

/// The words ds writes in its scene, declared to driftcore (DS-1335): each kind of the metamodel with its role, its
/// category (DS-427) and, for a row, its notation, the scene's own words beside them (dataclass, abstract, variables,
/// a function's signature, an enum's value), and the tags ds gives a box or a row, none written in a label: a class's
/// derived stereotypes and a member's flags.
class SceneWords {
 public:
  static std::vector<drift::core::scene::SceneKind> kinds(const model::Metamodel& metamodel);
  static std::vector<drift::core::scene::SceneTag> tags();
  /// A document that holds only the words, for driftcore's Vocabulary.
  static drift::core::scene::SceneDocument declared(const model::Metamodel& metamodel);
};

}  // namespace scene
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_SCENE_SCENEWORDS_HPP
