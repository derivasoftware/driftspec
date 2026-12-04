#ifndef DRIFTSPEC_MODEL_SPELLING_HPP
#define DRIFTSPEC_MODEL_SPELLING_HPP

#include <string>

namespace drift {
namespace ds {
namespace model {

/// How two names are spelled, one against the other.
class Spelling {
 public:
  /// One letter added, dropped or changed, or two neighbours swapped; a name is not apart from itself.
  static bool oneEditApart(const std::string& a, const std::string& b);
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_SPELLING_HPP
