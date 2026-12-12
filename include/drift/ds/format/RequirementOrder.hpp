#ifndef DRIFTSPEC_FORMAT_REQUIREMENTORDER_HPP
#define DRIFTSPEC_FORMAT_REQUIREMENTORDER_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/format/RequirementEntry.hpp"
#include "drift/ds/format/RequirementPlace.hpp"

namespace drift {
namespace ds {
namespace format {

/// The report's order of use cases, requirements and constraints (DS-270), one for every list of them: the report, CSV,
/// Markdown and the playground's table. Use cases, then requirements, then constraints, then a kind the three do not
/// name, each at the top of its tree followed by what sits under it, depth first, siblings in the order given.
class RequirementOrder {
 public:
  /// The entries in that order, each once. A top has no parent, or one the entries do not carry; a cycle with no top
  /// is not reached and so not listed.
  static std::vector<RequirementPlace> of(const std::vector<RequirementEntry>& entries);

 private:
  /// `at` and what sits under it, depth first; `out_walked` ends a cycle.
  static void walk(const std::map<std::string, std::vector<std::size_t>>& under, const std::vector<RequirementEntry>& entries,
                   std::size_t at, int depth, std::set<std::string>& out_walked, std::vector<RequirementPlace>& out_places);
};

}  // namespace format
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_FORMAT_REQUIREMENTORDER_HPP
