#ifndef DRIFTSPEC_SCENE_SCENELOOKS_HPP
#define DRIFTSPEC_SCENE_SCENELOOKS_HPP

#include <vector>

#include "drift/core/scene/StyleSource.hpp"

namespace drift {
namespace ds {
namespace scene {

/// How ds's domain draws its instances by default (DS-1353, REQ-01755-1): the drawn blocks of domains/driftspec as the
/// first sources of ds's tool layer, one per block at its .dd file and line. src/ds/scene/SceneLooks.cpp is generated
/// by driftdomain's look generator and checked in; tools/regenerate.py makes it again.
class SceneLooks {
 public:
  static std::vector<drift::core::scene::StyleSource> domain();
};

}  // namespace scene
}  // namespace ds
}  // namespace drift

#endif
