#include "drift/ds/export/MatchHints.hpp"

#include "drift/ds/model/Identity.hpp"

namespace drift {
namespace ds {
namespace exporter {

void MatchHints::add(const model::Model& model) {
  for (const auto& [id, e] : model.entities()) {
    names_[id] = e.name;
    if (!model::ArtefactName::matches(e.name)) continue;
    const model::ArtefactName artefact(e.name);
    // its id with the name it ends in written without the revision: the same place, any revision
    if (artefact.hasRevision() && id.size() >= e.name.size() && id.compare(id.size() - e.name.size(), e.name.size(), e.name) == 0) {
      lineages_[id] = id.substr(0, id.size() - e.name.size()) + artefact.withoutRevision().text();
    }
  }
}

std::string MatchHints::name(std::string_view key, std::string_view) const {
  const auto it = names_.find(std::string(key));
  return it == names_.end() ? std::string(key) : it->second;
}

std::string MatchHints::lineage(std::string_view key, std::string_view) const {
  const auto it = lineages_.find(std::string(key));
  return it == lineages_.end() ? std::string() : it->second;
}

bool MatchHints::related(std::string_view kindBefore, std::string_view kindAfter) const {
  if (kindBefore == kindAfter) return true;
  const auto either = [&](std::string_view a, std::string_view b) {
    return (kindBefore == a && kindAfter == b) || (kindBefore == b && kindAfter == a);
  };
  return either("function", "method") || either("package", "module");
}

}  // namespace exporter
}  // namespace ds
}  // namespace drift
