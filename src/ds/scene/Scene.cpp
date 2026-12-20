#include "drift/ds/scene/Scene.hpp"

#include "drift/ds/scene/Layout.hpp"
#include "drift/ds/scene/ModelIdentities.hpp"
#include "drift/ds/scene/SceneWords.hpp"

namespace drift {
namespace ds {
namespace scene {

// placed once, the map built once from what was placed, the layers taken once: kept for every build
Scene::Scene(const model::Model& model, const model::Metamodel& metamodel)
    : base_(Layout(model, metamodel).place()),
      map_(base_.nodes, ModelIdentities::shared()),
      layers_(LayerFactory::of(model, metamodel, map_)) {
  // the words ds writes, declared to driftcore (DS-1335): each kind with its role, what it is part of as the metamodel
  // says it (DS-427, written by the core as the scene's categories) and its rows' notation; the tags of boxes and rows
  base_.kinds = SceneWords::kinds(metamodel);
  base_.tags = SceneWords::tags();
  // several workspaces read together (REQ-00906-1): each one's root, the top package its spec is named after, so the
  // viewer tells a workspace from a box at the top of one (REQ-01725-1, DS-952); one workspace names none
  if (model.specs().several()) base_.specs = model.specs().names();
}

// the base document passed through every layer, in order
drift::core::scene::SceneDocument Scene::build() const {
  drift::core::scene::SceneDocument document = base_;
  for (const auto& layer : layers_) layer->decorate(document);
  return document;
}

}  // namespace scene
}  // namespace ds
}  // namespace drift
