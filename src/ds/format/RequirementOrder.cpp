#include "drift/ds/format/RequirementOrder.hpp"

namespace drift {
namespace ds {
namespace format {

std::vector<RequirementPlace> RequirementOrder::of(const std::vector<RequirementEntry>& entries) {
  std::set<std::string> known;
  for (const auto& e : entries) known.insert(e.id);
  std::map<std::string, std::vector<std::size_t>> under;  // what sits under each, in the order given
  std::vector<std::size_t> tops;
  for (std::size_t i = 0; i < entries.size(); ++i) {
    if (entries[i].parent.empty() || !known.count(entries[i].parent))
      tops.push_back(i);
    else
      under[entries[i].parent].push_back(i);
  }
  const auto named = [](const std::string& kind) { return kind == "usecase" || kind == "requirement" || kind == "constraint"; };
  std::vector<RequirementPlace> out;
  std::set<std::string> walked;
  for (const char* kind : {"usecase", "requirement", "constraint"})
    for (const std::size_t i : tops)
      if (entries[i].kind == kind) walk(under, entries, i, 0, walked, out);
  for (const std::size_t i : tops)
    if (!named(entries[i].kind)) walk(under, entries, i, 0, walked, out);
  return out;
}

void RequirementOrder::walk(const std::map<std::string, std::vector<std::size_t>>& under, const std::vector<RequirementEntry>& entries,
                            std::size_t at, int depth, std::set<std::string>& out_walked, std::vector<RequirementPlace>& out_places) {
  if (!out_walked.insert(entries[at].id).second) return;  // a cycle a design may write: each is listed once
  out_places.push_back({at, depth});
  const auto children = under.find(entries[at].id);
  if (children == under.end()) return;
  for (const std::size_t c : children->second) walk(under, entries, c, depth + 1, out_walked, out_places);
}

}  // namespace format
}  // namespace ds
}  // namespace drift
