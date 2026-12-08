#include "drift/ds/parse/DriftSpecLanguage.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

extern "C" const TSLanguage* tree_sitter_driftspec(void);

namespace drift {
namespace ds {
namespace parse {

const char* DriftSpecLanguage::nameOf(Field field) {
  // in the order of Field, which is the grammar's
  static const char* const names[] = {
      "action",   "base",      "body",     "bound",     "call",     "code",      "condition", "default",    "definition", "else_scenario",
      "entity",   "event",     "fails",    "failure",   "family",   "field",     "from",      "guard",      "id",         "key",
      "kind",     "left",      "many",     "modifier",  "name",     "negated",   "of",        "op",         "operator",   "operators",
      "optional", "otherwise", "overload", "ownership", "package",  "parameter", "params",    "prefix",     "property",   "realises",
      "relation", "result",    "returns",  "right",     "scenario", "scope",     "show",      "spec",       "subject",    "symbol",
      "target",   "text",      "title",    "to",        "type",     "value",     "variable",  "visibility",
  };
  return names[static_cast<std::size_t>(field)];
}

// where a syntax error sits, in DriftSpec's words (DS-523): the nearest of these around it
std::shared_ptr<const drift::core::parse::Language> DriftSpecLanguage::language() {
  static const std::shared_ptr<const drift::core::parse::Language> kLanguage = [] {
    auto made = std::make_shared<drift::core::parse::Language>();
    made->grammar = tree_sitter_driftspec();
    made->extension = ".ds";
    made->places = {{"class_body", "in a class"},        {"member_body", "in the body of a member"},
                    {"module", "in a module"},           {"package", "in a package"},
                    {"interface", "in an interface"},    {"operation", "in an operation"},
                    {"sequence", "in a sequence"},       {"state", "in a state machine"},
                    {"requirement", "in a requirement"}, {"verification", "in a verification"},
                    {"constraint", "in a constraint"},   {"usecase", "in a use case"},
                    {"diagram", "in a diagram"},         {"rule", "in a rule"},
                    {"definition", "in a definition"},   {"source_file", "at the top of the file"}};
    made->elsewhere = "at the top of the file";
    // what a place that takes an annotation or a field is completed with, after the keywords (DS-652); a member's
    // visibility marks first, so a member written with none is told which to write (DS-614, audit SIN-08)
    made->symbolWords =
        std::vector<std::pair<std::string, std::string>>{{"+", "+"}, {"-", "-"}, {"#", "#"}, {"@", "@annotation"}, {"name", "key: value"}};
    for (std::size_t i = 0; i <= static_cast<std::size_t>(Field::visibility); ++i) made->fields.emplace_back(nameOf(static_cast<Field>(i)));
    return std::shared_ptr<const drift::core::parse::Language>(made);
  }();
  return kLanguage;
}

}  // namespace parse
}  // namespace ds
}  // namespace drift
