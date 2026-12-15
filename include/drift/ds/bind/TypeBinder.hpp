#ifndef DRIFTSPEC_BIND_TYPEBINDER_HPP
#define DRIFTSPEC_BIND_TYPEBINDER_HPP

#include <string>
#include <vector>

#include "drift/ds/bind/BindContext.hpp"

namespace drift {
namespace ds {
namespace bind {

/// A type as the code writes it (DS-18, DS-356): every name in it the design declares is a reference from the holder, with
/// the holder's relation; a template parameter is a name of the holder's, never a class.
class TypeBinder {
 public:
  /// Relates `from` to every name of `type` the design declares; the type's text, trimmed.
  std::string bind(TSNode type, const BindContext& ctx, const std::string& scope, const std::string& from, const std::string& relation,
                   const std::string& multiplicity, const std::vector<std::string>& params,
                   const drift::core::finding::Location& location) const;
  /// Each name a type's text names, as TypeToken reads it and bind refers to it, left to right and once each, a template
  /// parameter of the holder's left out: `list[dict]` names list and dict (DS-1142). Appended to `out_names`.
  static void names(const std::string& text, const std::vector<std::string>& params, std::vector<std::string>& out_names);
  /// The names of a template parameter list, <F, G: Bound>.
  static std::vector<std::string> params(const drift::core::parse::TreeReader& reader, TSNode node);

  /// E-ANNOTATION-IN-TYPE when one of the language's annotations is written after the type on its line (REQ-00780-1).
  static void noAnnotationIn(const std::string& text, const BindContext& ctx, const std::string& from,
                             const drift::core::finding::Location& location);

 private:
  /// Whether a relation holds what it names: owns, refs or shares.
  static bool isOwnership(const std::string& relation);
  static bool contains(const std::vector<std::string>& items, const std::string& item);
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_TYPEBINDER_HPP
