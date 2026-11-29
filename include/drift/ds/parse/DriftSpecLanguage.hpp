#ifndef DRIFTSPEC_PARSE_DRIFTSPECLANGUAGE_HPP
#define DRIFTSPEC_PARSE_DRIFTSPECLANGUAGE_HPP

#include <memory>

#include "drift/core/parse/Language.hpp"
#include "drift/ds/parse/Field.hpp"

namespace drift {
namespace ds {
namespace parse {

/// DriftSpec as driftcore's parser reads it (DS-649, M4): its grammar (grammar/, tree_sitter_driftspec), ".ds", the
/// names of its grammar's fields in the order of Field, where a syntax error sits in DriftSpec's words, and the words a
/// place that takes an annotation or a field is completed with (DS-652). Built once
/// and shared by every parser of the language.
class DriftSpecLanguage {
 public:
  /// The language, the same one each time it is asked for.
  static std::shared_ptr<const drift::core::parse::Language> language();
  /// The name grammar.js gives `field`: "name", "else_scenario".
  static const char* nameOf(Field field);
};

}  // namespace parse
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_PARSE_DRIFTSPECLANGUAGE_HPP
