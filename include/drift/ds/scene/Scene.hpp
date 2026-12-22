#ifndef DRIFTSPEC_SCENE_SCENE_HPP
#define DRIFTSPEC_SCENE_SCENE_HPP

#include <memory>
#include <vector>

#include "drift/core/scene/Map.hpp"
#include "drift/core/scene/SceneDocument.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/scene/Layers.hpp"

namespace drift {
namespace ds {
namespace scene {

/// The scene module's entry point (DS-126): what the rest of ds asks of the scene, the document of
/// the whole model. Writing it (JSON, the viewer page) is a format's job (ds::format).
class IScene {
 public:
  virtual ~IScene() = default;
  virtual drift::core::scene::SceneDocument build() const = 0;
};

/// The scene of a model (DS-126): placed once, the map built once from what was placed, and the
/// layers each perspective draws over the same boxes, taken once; build passes the base document
/// through every layer in order. Every box sits inside its parent, once, so a viewer can zoom from the
/// system down to a member without anything moving.
class Scene : public IScene {
 public:
  /// The scene of `model`, written in `metamodel`, which names the kinds it draws (DS-351).
  Scene(const model::Model& model, const model::Metamodel& metamodel);
  drift::core::scene::SceneDocument build() const override;
  /// The design's layer of the presentation rules (DS-1336): the style blocks of the files read, by file and line,
  /// the reader's own workspace's last when several are read, so its rules win within the layer.
  static std::vector<drift::core::scene::StyleSource> styles(const model::Model& model);

 private:
  drift::core::scene::SceneDocument base_;
  drift::core::scene::Map map_;
  std::vector<std::unique_ptr<ILayer>> layers_;
};

}  // namespace scene
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_SCENE_SCENE_HPP
