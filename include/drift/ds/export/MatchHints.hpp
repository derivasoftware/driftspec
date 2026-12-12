#ifndef DRIFTSPEC_EXPORT_MATCHHINTS_HPP
#define DRIFTSPEC_EXPORT_MATCHHINTS_HPP

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "drift/core/delta/IMatchHints.hpp"
#include "drift/core/delta/Side.hpp"
#include "drift/ds/export/ILearntHints.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace exporter {

/// What only ds knows when driftcore's ladder matches two versions of a design (DS-1037, REQ-01477-1), told from the
/// models the versions were checked into: an entity's name is the one it was declared with; its lineage is its
/// artefact name without the revision (REQ-00004-2 is REQ-00004), in its scope, and only for an artefact written with
/// one; and a kind is related to itself, a function to a method and a package to a module, the moves ds's language
/// allows. It holds two versions, the one before and the one after: each add makes the version it is handed the one
/// after and the one after the one before, so the ladder is told each key as its own version names it (DS-1089), a
/// step keyed by its place most of all. Which class of the version after derives from which is its inherits relations,
/// followed up: what driftcore's lift asks of the tool (REQ-01496-1).
class MatchHints : public drift::core::delta::IMatchHints, public ILearntHints {
 public:
  /// Learns `model`'s names, lineages and inherits as the version after; the one after until now becomes the one before.
  void add(const model::Model& model) override;
  const drift::core::delta::IMatchHints& asked() const override { return *this; }
  /// As the version after names it, else the one before; the key itself when neither holds it.
  std::string name(std::string_view key, std::string_view kind) const override;
  std::string lineage(std::string_view key, std::string_view kind) const override;  ///< the same; "" for none
  std::string name(drift::core::delta::Side side, std::string_view key, std::string_view kind) const override;
  std::string lineage(drift::core::delta::Side side, std::string_view key, std::string_view kind) const override;
  bool related(std::string_view kindBefore, std::string_view kindAfter) const override;
  /// Whether `child` derives from `ancestor` in the version after, through any number of inherits.
  bool inheritsFrom(std::string_view child, std::string_view ancestor) const override;

 private:
  std::map<std::string, std::string> beforeNames_;     ///< by entity id: the name it was declared with
  std::map<std::string, std::string> beforeLineages_;  ///< by entity id: its artefact name, revision dropped
  std::map<std::string, std::string> afterNames_;
  std::map<std::string, std::string> afterLineages_;
  std::map<std::string, std::vector<std::string>> parents_;  ///< the version after's: what each class inherits from
};

}  // namespace exporter
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_EXPORT_MATCHHINTS_HPP
