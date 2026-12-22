#include "drift/ds/scene/Layout.hpp"

#include "drift/ds/scene/Projection.hpp"

namespace drift {
namespace ds {
namespace scene {

Layout::Layout(const model::Model& model, const model::Metamodel& metamodel) : model_(model), metamodel_(metamodel) {}

// The model is projected once, every member drawn: each node in ds's order of reading, each before its children, with
// its measures, and ds's placement profile. driftcore places every box from them, the boxes with private members
// hidden under its hide-private rule (DS-1346); ds places none (DS-1348).
drift::core::scene::SceneDocument Layout::place() const {
  const Projection full(model_, metamodel_, false);
  drift::core::scene::SceneDocument doc;
  for (const std::string& id : full.reading()) doc.nodes.push_back(full.nodes().at(id));
  doc.placement = Projection::profile();
  return doc;
}

}  // namespace scene
}  // namespace ds
}  // namespace drift
