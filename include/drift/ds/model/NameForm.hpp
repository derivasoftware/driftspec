#ifndef DRIFTSPEC_MODEL_NAMEFORM_HPP
#define DRIFTSPEC_MODEL_NAMEFORM_HPP

#include <cstddef>
#include <string>

namespace drift {
namespace ds {
namespace model {

/// What a written name is, read once (DS-734, REQ-00382-1): whether it is qualified (an @ or a :: outside an
/// overload's parameters), absolute (an @), an artefact's name, and how long its stem is (withoutRevision's cut). The
/// resolver and the linker read this instead of scanning the name again for each question.
struct NameForm {
  bool qualified = false;
  bool absolute = false;
  bool artefact = false;
  std::size_t stem = 0;
  /// The form of `name`: one pass for @ and :: as Identity::findOutsideParameters reads them, one count of its parts.
  static NameForm of(const std::string& name);
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_NAMEFORM_HPP
