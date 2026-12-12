#ifndef DRIFTSPEC_SCENE_LAYERS_HPP
#define DRIFTSPEC_SCENE_LAYERS_HPP

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/scene/Map.hpp"
#include "drift/core/scene/SceneDocument.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace scene {

/// What one perspective draws over the map (DS-126): a layer is built with the model and the map,
/// keeps them, and adds its part of the document; it knows no other layer.
class ILayer {
 public:
  virtual ~ILayer() = default;
  virtual void decorate(drift::core::scene::SceneDocument& out_document) = 0;
};

/// Structure: the relations between boxes, lifted to what the map draws, what each diagram shows, and
/// the titles of what the nodes answer to (REQ-00072-2). What a diagram shows is read in `metamodel` (DS-351).
class StructureLayer : public ILayer {
 public:
  StructureLayer(const model::Model& model, const model::Metamodel& metamodel, const drift::core::scene::Map& map);
  void decorate(drift::core::scene::SceneDocument& out_document) override;

 private:
  void links(drift::core::scene::SceneDocument& out_document) const;
  void diagrams(drift::core::scene::SceneDocument& out_document) const;
  void titles(drift::core::scene::SceneDocument& out_document) const;
  const model::Model& model_;
  const model::Metamodel& metamodel_;
  const drift::core::scene::Map& map_;
};

/// Behaviour: every public behaviour, each written once, and the tours that replay them (REQ-00073-2).
class BehaviourLayer : public ILayer {
 public:
  BehaviourLayer(const model::Model& model, const drift::core::scene::Map& map);
  void decorate(drift::core::scene::SceneDocument& out_document) override;

 private:
  void tours(drift::core::scene::SceneDocument& out_document);
  int behaviourOf(const std::string& sequence, const std::string& scenario, drift::core::scene::SceneDocument& out_document);
  std::map<std::pair<std::string, std::string>, int> index_;
  std::map<std::string, std::string> calls_;  // message -> the operation it calls
  const model::Model& model_;
  const drift::core::scene::Map& map_;
};

/// Trace: requirements, constraints and use cases, what answers to them and what proves them
/// (REQ-00078-1, REQ-00083-1).
class TraceLayer : public ILayer {
 public:
  TraceLayer(const model::Model& model, const drift::core::scene::Map& map);
  void decorate(drift::core::scene::SceneDocument& out_document) override;

 private:
  void requirements(drift::core::scene::SceneDocument& out_document);
  void verifications(drift::core::scene::SceneDocument& out_document);
  void answers(drift::core::scene::SceneDocument& out_document) const;
  std::map<std::string, size_t> at_;
  std::map<std::string, size_t> verificationAt_;
  const model::Model& model_;
  const drift::core::scene::Map& map_;
};

/// Walkthroughs (DS-471): each walkthrough the model writes, from the one record model::Walkthroughs builds, what its
/// steps light by identity (DS-470) and a sequence step given the behaviour it replays.
class WalkthroughLayer : public ILayer {
 public:
  WalkthroughLayer(const model::Model& model,
                   const drift::core::scene::Map& map);  ///< the map as every layer is given it: a step lights by identity
  void decorate(drift::core::scene::SceneDocument& out_document) override;

 private:
  const model::Model& model_;
};

/// Rules: each rule and definition where it is written, and what breaks it, placed on the map (REQ-00099-1); the
/// kind of each is named by `metamodel` (DS-351).
class RulesLayer : public ILayer {
 public:
  RulesLayer(const model::Model& model, const model::Metamodel& metamodel, const drift::core::scene::Map& map);
  void decorate(drift::core::scene::SceneDocument& out_document) override;

 private:
  std::string place(std::string id) const;
  const model::Model& model_;
  const model::Metamodel& metamodel_;
  const drift::core::scene::Map& map_;
};

/// The one place that names the concrete layers (DS-390), as check's Steps names the steps.
class LayerFactory {
 public:
  /// The layers, in the order they decorate; those that read the language are handed `metamodel` (DS-351).
  static std::vector<std::unique_ptr<ILayer>> of(const model::Model& model, const model::Metamodel& metamodel,
                                                 const drift::core::scene::Map& map);
};

}  // namespace scene
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_SCENE_LAYERS_HPP
