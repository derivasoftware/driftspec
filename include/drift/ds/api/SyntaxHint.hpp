#ifndef DRIFTSPEC_API_SYNTAXHINT_HPP
#define DRIFTSPEC_API_SYNTAXHINT_HPP

#include <string>

namespace drift {
namespace ds {
namespace api {

/// What to write instead, when a syntax error stops at a form brought from code or from PlantUML (DS-853, LANG-04):
/// `stock.has(item)` in a sequence, `Open --> Paid` in a state machine, `==` or `and` in a rule, an import.
class SyntaxHint {
 public:
  /// The hint for an error at `line` (from 1) of `text`, whose detail from the parser is `where` (it says "at the top
  /// of the file", "in a rule"...); "" when the line holds no form the table knows. Starts with "; ".
  static std::string of(const std::string& text, int line, const std::string& where);

 private:
  static std::string lineOf(const std::string& text, int line);  // without its indentation; "" past the end
  static std::string forLine(const std::string& written, const std::string& where);
  static bool startsWith(const std::string& text, const std::string& start);
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_SYNTAXHINT_HPP
