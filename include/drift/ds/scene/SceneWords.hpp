#ifndef DRIFTSPEC_SCENE_SCENEWORDS_HPP
#define DRIFTSPEC_SCENE_SCENEWORDS_HPP

#include <string>
#include <vector>

#include "drift/core/scene/SceneDocument.hpp"
#include "drift/core/scene/SceneKind.hpp"
#include "drift/core/scene/SceneTag.hpp"
#include "drift/core/scene/SceneView.hpp"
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
  /// ds's own layer of rules (DS-1337), after its domain's looks (DS-1353): the letter, chip and accent of each word
  /// its scene adds, dataclass and abstract, which no entity of the domain is; it names no kind of the domain
  static const std::string& style();
  /// How ds's page is made: its perspectives, its panels, a card's tabs, a closed module's counts and the words it says.
  static drift::core::scene::SceneView view();
  /// A document that holds only the words, for driftcore's Vocabulary.
  static drift::core::scene::SceneDocument declared(const model::Metamodel& metamodel);

 private:
  /// A kind's role: package, module and deployment containers, interface a contract, enum a value, function a
  /// function, a member a member, the rest types.
  static drift::core::scene::Role roleOf(model::Kind kind);
  /// A row kind's notation; "" for a kind that is no row.
  static std::string notationOf(model::Kind kind);
};

}  // namespace scene
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_SCENE_SCENEWORDS_HPP
