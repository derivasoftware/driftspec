#ifndef DRIFTSPEC_MODEL_MODULEVARIABLES_HPP
#define DRIFTSPEC_MODEL_MODULEVARIABLES_HPP

#include <vector>

namespace drift {
namespace ds {
namespace model {

struct Entity;

/// A module's variables (DS-26, DS-983): its attributes, in the order they are written. The class diagram's box and
/// the viewer's box of a module's variables both list them from here, so the two drawings say the same.
class ModuleVariables {
 public:
  /// The attributes among a module's members, in the order they are written: by file, then line; between two of one
  /// line, as they were given.
  static std::vector<const Entity*> of(const std::vector<const Entity*>& members);
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_MODULEVARIABLES_HPP
