#include "drift/ds/scene/Scene.hpp"

#include <algorithm>
#include <tuple>

#include "drift/ds/scene/Layout.hpp"
#include "drift/ds/scene/ModelIdentities.hpp"
#include "drift/ds/scene/SceneLooks.hpp"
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
  base_.view = SceneWords::view();
  // several workspaces read together (REQ-00906-1): each one's root, the top package its spec is named after, so the
  // viewer tells a workspace from a box at the top of one (REQ-01725-1, DS-952); one workspace names none
  if (model.specs().several()) base_.specs = model.specs().names();
  // the tool's layer first: its domain's looks, one source per drawn block (DS-1353), then ds's own words (DS-1337);
  // then the design's style blocks. driftcore reads and resolves them, the core's layer below them all, and places by
  // what they say (DS-1336)
  base_.styles = SceneLooks::domain();
  base_.styles.push_back({drift::core::scene::StyleLayer::Tool, "", 1, SceneWords::style()});
  const auto design = styles(model);
  base_.styles.insert(base_.styles.end(), design.begin(), design.end());
}

std::vector<drift::core::scene::StyleSource> Scene::styles(const model::Model& model) {
  const auto& names = model.specs().names();
  // the reader's workspace is the first given; the others in the order given, then the reader's
  const auto rank = [&](const std::string& file) {
    const auto at = std::find(names.begin(), names.end(), model.specs().specOf(file));
    const int i = at == names.end() ? 0 : static_cast<int>(at - names.begin());
    return i == 0 ? static_cast<int>(names.size()) : i;
  };
  std::vector<const model::StyleBlock*> blocks;
  for (const auto& b : model.styles()) blocks.push_back(&b);
  std::stable_sort(blocks.begin(), blocks.end(), [&](const model::StyleBlock* a, const model::StyleBlock* b) {
    return std::make_tuple(rank(a->location.file), a->location.file, a->location.line) <
           std::make_tuple(rank(b->location.file), b->location.file, b->location.line);
  });
  std::vector<drift::core::scene::StyleSource> out;
  for (const auto* b : blocks) out.push_back({drift::core::scene::StyleLayer::Design, b->location.file, b->location.line, b->text});
  return out;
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
