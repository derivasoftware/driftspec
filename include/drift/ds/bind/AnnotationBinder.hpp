#ifndef DRIFTSPEC_BIND_ANNOTATIONBINDER_HPP
#define DRIFTSPEC_BIND_ANNOTATIONBINDER_HPP

#include <string>
#include <vector>

#include "drift/ds/bind/BindContext.hpp"

namespace drift {
namespace ds {
namespace bind {

/// The annotations every construct may write (DS-356): each a reference from the entity for the checker to resolve, with
/// the relation the metamodel gives its word; a word the language does not know is kept as a link and said (DS-210).
class AnnotationBinder {
 public:
  /// The annotations written in `node`, noted from `from` and read in `scope`.
  void bind(TSNode node, const BindContext& ctx, const std::string& from, const std::string& scope) const;

 private:
  /// What an annotation means from an entity of `from`'s kind: its relation, or the one it has on a verification.
  static std::string relationOf(model::Kind from, const model::AnnotationSpec& spec);
  /// The relation `@word X` makes when `writer` is a requirement (satisfies) or a constraint (constrained-by) and the
  /// word is a design kind that may start it: X, of that kind, satisfies or obeys the writer (REQ-00960-1); "" else.
  static std::string realiserRelation(const model::Metamodel& metamodel, const std::string& word, model::Kind writer);
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_ANNOTATIONBINDER_HPP
