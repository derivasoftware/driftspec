#ifndef DRIFTSPEC_FORMAT_REQUIREMENTROWS_HPP
#define DRIFTSPEC_FORMAT_REQUIREMENTROWS_HPP

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/format/RequirementRow.hpp"
#include "drift/ds/scene/Document.hpp"

namespace drift {
namespace ds {
namespace format {

/// The requirements of a selection as rows (DS-195): which ones a diagram shows, by the one rule the report reads them
/// with, and each as a row, in the report's order: use cases, then requirements, then constraints, each at the top of
/// its tree followed by what refines it, depth first.
class RequirementRows {
 public:
  /// For each requirement, the diagrams that show one of the nodes answering to it, a member counting for its box.
  static std::map<std::string, std::set<std::string>> shownIn(const scene::SceneDocument& document);
  /// The identities a diagram shows by that rule; every requirement, constraint and use case when `diagram` is empty;
  /// nothing when the scene has no diagram so named.
  static std::optional<std::vector<std::string>> selected(const scene::SceneDocument& document, const std::string& diagram);
  /// The rows of the requirements `ids` names, in the report's order.
  static std::vector<RequirementRow> of(const scene::SceneDocument& document, const std::vector<std::string>& ids);

 private:
  /// `r` and what refines it, depth first, each once: `out_walked` ends a cycle of refines.
  static void walk(const scene::SceneDocument& document, const scene::Requirement& r, const std::set<std::string>& ids,
                   std::set<std::string>& out_walked, std::vector<RequirementRow>& out_rows);
};

}  // namespace format
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_FORMAT_REQUIREMENTROWS_HPP
