#include "drift/ds/export/StaleRevisions.hpp"

#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>

#include "drift/ds/model/Code.hpp"
#include "drift/ds/model/Identity.hpp"

namespace drift {
namespace ds {
namespace exporter {

std::vector<drift::core::finding::Finding> StaleRevisions::of(const model::Metamodel& metamodel, const model::Model& before,
                                                              const model::Model& after, const drift::core::delta::ModelDelta& delta,
                                                              const drift::core::delta::Correspondence& pairs) {
  std::map<std::string, std::set<std::string>> changed;  // by identity: what of its claim changed
  for (const auto& c : delta.changed)
    for (const std::string& f : c.fields)
      if (claims(f)) changed[c.key].insert(f);
  // a link removed and the same link added to the target's next version followed it: no change of what it claims
  std::multiset<std::tuple<std::string, std::string, std::string>> added;
  for (const auto& r : delta.relationsAdded)
    if (links(r.kind)) added.insert({r.kind, r.from, r.to});
  for (const auto& r : delta.relationsRemoved) {
    if (!links(r.kind)) continue;
    const std::optional<std::string_view> to = pairs.followed(r.to);
    const auto followed = to ? added.find({r.kind, r.from, std::string(*to)}) : added.end();
    if (followed != added.end())
      added.erase(followed);
    else
      changed[r.from].insert(r.kind);
  }
  for (const auto& [kind, from, to] : added) changed[from].insert(kind);

  std::vector<drift::core::finding::Finding> out;
  for (const auto& [id, what] : changed) {
    const model::Entity* was = before.find(id);
    const model::Entity* is = after.find(id);
    if (was == nullptr || is == nullptr || was->kind != is->kind || !metamodel.isArtefact(was->kind)) continue;
    const auto status = was->fields.find("status");
    if (status == was->fields.end() || status->second != "approved") continue;
    std::string list;
    for (const std::string& w : what) list += (list.empty() ? "" : ", ") + w;
    const std::string revision = next(is->name);
    out.push_back(metamodel.finding(model::Code::W_REVISION_STALE,
                                    is->name + " was approved and its " + list + " changed under the same revision; write it as " +
                                        (revision.empty() ? "a new revision" : revision) + " and remove " + is->name +
                                        " in the same commit",
                                    is->location, id));
  }
  return out;
}

bool StaleRevisions::claims(std::string_view field) {
  if (field.empty() || field.front() == '@') return false;  // its name, flags and place: not what it says
  if (field == "tests") return false;                       // links to the tests that run, not what the verification says
  return field != "status" && field != "tags" && field != "owner" && field != "parent" && field != "kind";
}

bool StaleRevisions::links(std::string_view relation) { return relation == "refines" || relation == "verifies"; }

std::string StaleRevisions::next(const std::string& name) {
  if (!model::ArtefactName::matches(name)) return "";
  const model::ArtefactName artefact(name);
  if (!artefact.hasRevision()) return "";
  const std::string stem = artefact.withoutRevision().text();
  return stem + "-" + std::to_string(std::stoul(name.substr(stem.size() + 1)) + 1);
}

}  // namespace exporter
}  // namespace ds
}  // namespace drift
