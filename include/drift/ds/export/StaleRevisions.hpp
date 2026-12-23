#ifndef DRIFTSPEC_EXPORT_STALEREVISIONS_HPP
#define DRIFTSPEC_EXPORT_STALEREVISIONS_HPP

#include <string>
#include <string_view>
#include <vector>

#include "drift/core/delta/Correspondence.hpp"
#include "drift/core/delta/ModelDelta.hpp"
#include "drift/core/finding/Finding.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace exporter {

/// The artefacts whose claim changed between two versions of a design while they kept their revision (DS-1099,
/// REQ-01540-1): W-REVISION-STALE on each artefact approved in the version before, at its place in the one after. Its
/// claim is what it says and how it is proved: every field it writes but its status, tags, owner and tests (title,
/// text, rationale, a verification's method, a constraint's bok, a use case's signature), and its refines and verifies
/// links. The tests a verification lists are links to what runs, not what it says. A link that follows its target to
/// the target's next revision, as the ladder paired them, is no change; a draft, and a status alone, are never stale.
class StaleRevisions {
 public:
  /// The findings, by identity, between the two models whose facts gave `delta` and `pairs`.
  static std::vector<drift::core::finding::Finding> of(const model::Metamodel& metamodel, const model::Model& before,
                                                       const model::Model& after, const drift::core::delta::ModelDelta& delta,
                                                       const drift::core::delta::Correspondence& pairs);

 private:
  static bool claims(std::string_view field);        ///< a written field that says what an artefact claims
  static bool links(std::string_view relation);      ///< a link that is part of an artefact's claim
  static std::string next(const std::string& name);  ///< REQ-00001-1 is REQ-00001-2; "" for a name with no revision
};

}  // namespace exporter
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_EXPORT_STALEREVISIONS_HPP
