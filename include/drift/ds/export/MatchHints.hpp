#ifndef DRIFTSPEC_EXPORT_MATCHHINTS_HPP
#define DRIFTSPEC_EXPORT_MATCHHINTS_HPP

#include <map>
#include <string>
#include <string_view>

#include "drift/core/delta/IMatchHints.hpp"
#include "drift/ds/export/ILearntHints.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace exporter {

/// What only ds knows when driftcore's ladder matches two versions of a design (DS-1037, REQ-01477-1), told from the
/// models the versions were checked into: an entity's name is the one it was declared with; its lineage is its
/// artefact name without the revision (REQ-00004-2 is REQ-00004), in its scope, and only for an artefact written with
/// one; and a kind is related to itself, a function to a method and a package to a module, the moves ds's language
/// allows. One object answers for both versions: a key is one entity's in each, and names it the same.
class MatchHints : public drift::core::delta::IMatchHints, public ILearntHints {
 public:
  /// Learns the names and lineages of `model`'s entities; called once for each version.
  void add(const model::Model& model) override;
  const drift::core::delta::IMatchHints& asked() const override { return *this; }
  std::string name(std::string_view key, std::string_view kind) const override;     ///< the key itself when unknown
  std::string lineage(std::string_view key, std::string_view kind) const override;  ///< "" for none
  bool related(std::string_view kindBefore, std::string_view kindAfter) const override;

 private:
  std::map<std::string, std::string> names_;     ///< by entity id: the name it was declared with
  std::map<std::string, std::string> lineages_;  ///< by entity id: its artefact name, revision dropped
};

}  // namespace exporter
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_EXPORT_MATCHHINTS_HPP
