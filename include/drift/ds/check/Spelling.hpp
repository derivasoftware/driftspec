#ifndef DRIFTSPEC_CHECK_SPELLING_HPP
#define DRIFTSPEC_CHECK_SPELLING_HPP

#include <string>

namespace drift {
namespace ds {
namespace check {

/// How the checks tell a misspelt name from another word: a language's name (DS-584) and a rule's field (COR-04).
class Spelling {
 public:
  /// Whether `a` and `b` differ by one letter added, dropped or changed, or by two neighbours swapped.
  static bool oneEditApart(const std::string& a, const std::string& b);
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_SPELLING_HPP
