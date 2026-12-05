#ifndef DRIFTSPEC_API_SYNTAXHINT_HPP
#define DRIFTSPEC_API_SYNTAXHINT_HPP

#include <optional>
#include <string>

#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace api {

/// The first line inside a block, where a syntax error at the block's brace is told (DS-877).
struct Inside {
  int line = 0;         ///< 1-based
  int column = 0;       ///< 1-based, where its text starts
  std::string written;  ///< the line as it stands, without its indentation
  std::string place;    ///< the block it is in: "in a sequence"
};

/// What to write instead, when a syntax error stops at a form brought from code or from PlantUML (DS-853, LANG-04):
/// `stock.has(item)` in a sequence, `Open --> Paid` in a state machine, `==` or `and` in a rule, an import.
class SyntaxHint {
 public:
  /// The hint for an error at `line` (from 1) of `text`, whose detail from the parser is `where` (it says "at the top
  /// of the file", "in a rule"...); "" when the line holds no form the table knows. Starts with "; ".
  static std::string of(const std::string& text, int line, const std::string& where);

  /// Where the mistake is when the parser stops at the brace that opens a block (M39, DS-877): the first line inside it.
  /// The block is one whose first word names a kind of the metamodel; none when the error is elsewhere, the word names no
  /// kind, or the block is empty.
  static std::optional<Inside> insideTheBlock(const std::string& text, int line, int column, const model::Metamodel& metamodel);

 private:
  static std::string lineOf(const std::string& text, int line);     // without its indentation; "" past the end
  static std::string rawLineOf(const std::string& text, int line);  // as written; "" past the end
  static std::string forLine(const std::string& written, const std::string& where);
  static bool startsWith(const std::string& text, const std::string& start);
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_SYNTAXHINT_HPP
