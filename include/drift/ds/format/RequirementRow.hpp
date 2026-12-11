#ifndef DRIFTSPEC_FORMAT_REQUIREMENTROW_HPP
#define DRIFTSPEC_FORMAT_REQUIREMENTROW_HPP

#include <string>
#include <vector>

namespace drift {
namespace ds {
namespace format {

/// One requirement, constraint or use case as a table lists it (DS-195): what it is, what it refines, what realises it
/// and what verifies it.
struct RequirementRow {
  std::string id;
  std::string kind;  ///< requirement, constraint or usecase
  std::string title;
  std::string status;                   ///< draft, approved, obsolete, or empty when not written
  std::string refines;                  ///< the one it refines; empty at the top
  std::vector<std::string> realisedBy;  ///< the identities that answer to it, as the report names them
  std::vector<std::string> verifiedBy;  ///< the verifications that prove it
};

}  // namespace format
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_FORMAT_REQUIREMENTROW_HPP
