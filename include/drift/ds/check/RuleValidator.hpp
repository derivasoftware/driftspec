#ifndef DRIFTSPEC_CHECK_RULEVALIDATOR_HPP
#define DRIFTSPEC_CHECK_RULEVALIDATOR_HPP

#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/rules/Checks.hpp"
#include "drift/core/rules/IDomain.hpp"
#include "drift/core/rules/INames.hpp"
#include "drift/core/rules/IPlaces.hpp"
#include "drift/core/rules/RuleCode.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/model/Code.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// Whether each rule, definition and table is well formed before it is evaluated (REQ-00097-1, DS-380): everything
/// it names exists in the metamodel or the model, every definition it applies takes that many arguments, every
/// variable is bound by a positive literal before anything tests it, and no relation literal can never match. It
/// reads the language through the seams the core's rule engine reads a tool by (DS-1201 T4-0: the domain, names, places
/// and checks), the facts for the model, and keeps what it finds for the evaluator to take.
class RuleValidator {
 public:
  RuleValidator(const drift::core::rules::IDomain& domain, const drift::core::rules::INames& names,
                const drift::core::rules::IPlaces& places, const Facts& facts, const drift::core::rules::Checks<model::Code>& checks)
      : domain_(domain), names_(names), places_(places), facts_(facts), checks_(checks) {}

  /// Whether a formula is well formed; each name it writes and the identity it resolves to ("" when it names nothing)
  /// is added to `out_resolved` in the order it is read.
  bool validate(const std::string& id, const drift::core::rules::Formula& formula,
                std::vector<std::pair<std::string, std::string>>& out_resolved);
  /// A relation literal whose bound end is a kind the relation never joins there (W-RULE-NEVER-MATCHES, DS-213).
  void checkVacuity(const std::string& id, const drift::core::rules::Formula& formula);
  /// Whether checkVacuity found a literal of this body, not a negated one, that matches nothing (REQ-00753-1).
  bool matchesNothing(const std::vector<drift::core::rules::Literal>& body) const {
    return empty_.count(static_cast<const void*>(&body)) > 0;
  }
  /// What it has found so far, in the order found; the list is left empty.
  std::vector<drift::core::finding::Finding> take();
  /// The patterns the formula it last validated matches against, each as written and compiled once (DS-403); the list
  /// is left empty.
  std::vector<std::pair<std::string, std::regex>> takePatterns();

 private:
  /// Whether what a literal reads, a field or a kind, is one that can be, and compared with a value it can take (REQ-00752-1).
  bool validateRead(const std::string& id, const drift::core::rules::Literal& l);
  std::string misspelt(const std::string& field) const;
  /// The variables more than one literal of these bodies uses, or one literal and a name of the formula (REQ-00750-1).
  static std::set<std::string> usedAgain(const std::vector<std::vector<drift::core::rules::Literal>>& bodies,
                                         const std::vector<std::string>& named);
  /// How to write `name` where no definition in scope declares it: "; it is declared as <identity>" for each definition
  /// of that name elsewhere, or "" when there is none (DS-1144).
  std::string declaredElsewhere(const std::string& name) const;
  bool validateBody(const std::string& id, const std::vector<drift::core::rules::Literal>& body, const std::set<std::string>& again,
                    std::set<std::string>& out_bound, std::set<std::string>& out_told,
                    std::vector<std::pair<std::string, std::string>>& out_resolved);
  /// Whether the pattern a literal matches against is a string that compiles; kept compiled when it does (DS-403).
  bool validatePattern(const std::string& id, const drift::core::rules::Literal& l);
  /// has(x.f, v) reads a field some kind declares a list of names, or one no kind declares (DS-1142).
  bool validateList(const std::string& id, const drift::core::rules::Literal& l);
  void report(drift::core::rules::RuleCode code, const std::string& owner, const std::string& message,
              const drift::core::finding::Location& at);

  const drift::core::rules::IDomain& domain_;
  const drift::core::rules::INames& names_;
  const drift::core::rules::IPlaces& places_;
  const Facts& facts_;
  const drift::core::rules::Checks<model::Code>& checks_;
  std::vector<drift::core::finding::Finding> found_;
  std::set<const void*>
      empty_;  ///< the bodies with a literal that matches nothing, by their address alone, never read through (DS-802, DS-901)
  std::vector<std::pair<std::string, std::regex>> patterns_;  ///< compiled since the last takePatterns
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_RULEVALIDATOR_HPP
