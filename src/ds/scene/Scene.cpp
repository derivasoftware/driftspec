#include "drift/ds/scene/Scene.hpp"

#include "drift/ds/scene/Layout.hpp"
#include "drift/ds/scene/ModelIdentities.hpp"

namespace drift {
namespace ds {
namespace scene {

// placed once, the map built once from what was placed, the layers taken once: kept for every build
Scene::Scene(const model::Model& model, const model::Metamodel& metamodel)
    : base_(Layout(model, metamodel).place()),
      map_(base_.nodes, ModelIdentities::shared()),
      layers_(LayerFactory::of(model, metamodel, map_)) {
  // what each kind is part of, as the metamodel says it (DS-427): the layers keep what each perspective draws
  for (const auto& k : metamodel.kinds())
    base_.categories.push_back({metamodel.nameOf(k.kind), model::Metamodel::categoryName(k.category)});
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
