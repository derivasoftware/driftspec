#include "drift/ds/scene/ModelIdentities.hpp"

#include "drift/ds/model/Identity.hpp"

namespace drift {
namespace ds {
namespace scene {

std::string ModelIdentities::subject(const std::string& identity) const { return model::Identity(identity).subject().text(); }

std::string ModelIdentities::scenario(const std::string& identity) const { return model::Identity(identity).scenario(); }

const ModelIdentities& ModelIdentities::shared() {
  static const ModelIdentities identities;
  return identities;
}

}  // namespace scene
}  // namespace ds
}  // namespace drift
