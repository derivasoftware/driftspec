#include "drift/ds/export/MatchHints.hpp"

#include <set>
#include <utility>

#include "drift/ds/model/Identity.hpp"

namespace drift {
namespace ds {
namespace exporter {

void MatchHints::add(const model::Model& model) {
  beforeNames_ = std::move(afterNames_);  // the version after until now is the one before
  beforeLineages_ = std::move(afterLineages_);
  afterNames_.clear();
  afterLineages_.clear();
  parents_.clear();
  for (const auto& [id, e] : model.entities()) {
    afterNames_[id] = e.name;
    if (!model::ArtefactName::matches(e.name)) continue;
    const model::ArtefactName artefact(e.name);
    // its id with the name it ends in written without the revision: the same place, any revision
    if (artefact.hasRevision() && id.size() >= e.name.size() && id.compare(id.size() - e.name.size(), e.name.size(), e.name) == 0) {
      afterLineages_[id] = id.substr(0, id.size() - e.name.size()) + artefact.withoutRevision().text();
    }
  }
  for (const auto& r : model.index().relationsOfKind("inherits")) parents_[r.from].push_back(r.to);
}

std::string MatchHints::name(std::string_view key, std::string_view) const {
  const std::string k(key);
  if (const auto it = afterNames_.find(k); it != afterNames_.end()) return it->second;
  const auto it = beforeNames_.find(k);
  return it == beforeNames_.end() ? k : it->second;
}

std::string MatchHints::lineage(std::string_view key, std::string_view) const {
  const std::string k(key);
  if (const auto it = afterLineages_.find(k); it != afterLineages_.end()) return it->second;
  const auto it = beforeLineages_.find(k);
  return it == beforeLineages_.end() ? std::string() : it->second;
}

std::string MatchHints::name(drift::core::delta::Side side, std::string_view key, std::string_view) const {
  const auto& names = side == drift::core::delta::Side::Before ? beforeNames_ : afterNames_;
  const auto it = names.find(std::string(key));
  return it == names.end() ? std::string(key) : it->second;
}

std::string MatchHints::lineage(drift::core::delta::Side side, std::string_view key, std::string_view) const {
  const auto& lineages = side == drift::core::delta::Side::Before ? beforeLineages_ : afterLineages_;
  const auto it = lineages.find(std::string(key));
  return it == lineages.end() ? std::string() : it->second;
}

bool MatchHints::inheritsFrom(std::string_view child, std::string_view ancestor) const {
  // up the inherits of the version after, each class once, so a cycle a design may write ends
  std::vector<std::string> todo{std::string(child)};
  std::set<std::string> seen;
  while (!todo.empty()) {
    const std::string at = std::move(todo.back());
    todo.pop_back();
    if (!seen.insert(at).second) continue;
    const auto up = parents_.find(at);
    if (up == parents_.end()) continue;
    for (const auto& parent : up->second) {
      if (parent == ancestor) return true;
      todo.push_back(parent);
    }
  }
  return false;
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
