#ifndef DRIFTSPEC_SCENE_MODELIDENTITIES_HPP
#define DRIFTSPEC_SCENE_MODELIDENTITIES_HPP

#include <string>

#include "drift/core/scene/IIdentities.hpp"

namespace drift {
namespace ds {
namespace scene {

/// How ds spells a behaviour's identity, lent to the core's scene and viewer (DS-1072): X::sequence or
/// X::sequence/scenario, read by the model's Identity, so the scene lands a behaviour on its subject and names its
/// scenario as ds writes it. It holds nothing: one serves every scene.
class ModelIdentities : public drift::core::scene::IIdentities {
 public:
  std::string subject(const std::string& identity) const override;
  std::string scenario(const std::string& identity) const override;
  /// The one every scene and page of ds is lent: it outlives them all.
  static const ModelIdentities& shared();
};

}  // namespace scene
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_SCENE_MODELIDENTITIES_HPP
