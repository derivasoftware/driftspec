#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <vector>

#include "Shared.hpp"
#include "drift/ds/check/ArtefactChecks.hpp"
#include "drift/ds/check/Evaluator.hpp"
#include "drift/ds/check/FieldChecks.hpp"
#include "drift/ds/check/FieldValueChecks.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/check/StructureChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

std::string StructureCheck::name() const { return "structure"; }

std::vector<std::string> StructureCheck::needs() const {
  // the finished model: every field and relation the enriching steps write
  return {"linker", "behaviour", "derivation"};
}

StructureCheck::StructureCheck(const Context& context)
    : context_(&context), model_(&context.model()), metamodel_(&context.metamodel()), resolver_(&context.resolver()) {}

std::vector<drift::core::finding::Finding> StructureCheck::check() {
  found_.clear();
  checkOwnershipCycles();
  // E-REFINES-CYCLE and E-INHERITANCE-CYCLE: generated from the driftspec domain (DS-596): a class's here, a
  // requirement's and a use case's in ArtefactChecks (checkArtefacts)
  StructureChecks::run(*context_, found_);
  checkRefinesUpward();
  checkSatisfiesHome();
  checkArtefacts();
  checkExtensions();
  // W-FIELD-UNKNOWN, then W-FIELD-VALUE: generated from the driftspec domain, their checks over every module's kinds
  // (DS-596, DS-1106, DS-1109); W-FIELD-VALUE's apart, so its findings follow W-FIELD-UNKNOWN's as checkFields' did
  FieldChecks::run(*context_, found_);
  FieldValueChecks::run(*context_, found_);
  std::vector<drift::core::finding::Finding> out;
  out.swap(found_);
  return out;
}

// A owns B and B owns A: nobody can create either (R16). Self-composition (a tree) is fine.
void StructureCheck::checkOwnershipCycles() {
  struct Edge {
    std::string to;
    drift::core::finding::Location location;
  };
  std::map<std::string, std::vector<Edge>> owns;
  for (const auto& r : model_->index().relationsOfKind("owns")) {
    const model::Entity* attribute = model_->find(r.from);
    const model::Entity* part = model_->find(r.to);
    if (!attribute || !part || part->expected) continue;
    const std::string whole = attribute->scope;
    if (whole.empty() || whole == r.to) continue;
    owns[whole].push_back({r.to, r.location});
  }
  std::set<std::string> reportedCycles;
  std::vector<std::string> path;
  std::set<std::string> onPath;
  std::set<std::string> done;
  std::function<void(const std::string&)> walk = [&](const std::string& node) {
    path.push_back(node);
    onPath.insert(node);
    for (const auto& edge : owns[node]) {
      if (onPath.count(edge.to)) {
        std::vector<std::string> cycle(std::find(path.begin(), path.end(), edge.to), path.end());
        std::vector<std::string> key = cycle;
        std::sort(key.begin(), key.end());
        if (reportedCycles.insert(join(key, "|")).second) {
          found_.push_back(context_->bound(
              context_->metamodel().finding(model::Code::E_OWNERSHIP_CYCLE,
                                            "composition cycle: " + join(cycle, " owns ") + " owns " + edge.to, edge.location,
                                            cycle.front()),  // the subject: where the sentence starts the cycle
              cycle));                                       // every class of the cycle (DS-1121)
        }
      } else if (!done.count(edge.to)) {
        walk(edge.to);
      }
    }
    onPath.erase(node);
    path.pop_back();
    done.insert(node);
  };
  for (const auto& pair : owns) {
    if (!done.count(pair.first)) walk(pair.first);
  }
}

// A requirement refines one written further down the containment axis: the box of the refined requirement lies
// inside the box of the one that refines it, the detail above what it details (DS-214).
void StructureCheck::checkRefinesUpward() {
  const auto inside = [](const std::string& inner, const std::string& outer) {
    if (inner.size() <= outer.size() || inner.compare(0, outer.size(), outer) != 0) return false;
    const char after = inner[outer.size()];
    return outer.back() == '@' || after == '@' || after == ':';
  };
  for (const auto& r : model_->index().relationsOfKind("refines")) {
    const model::Entity* child = model_->find(r.from);
    const model::Entity* parent = model_->find(r.to);
    if (!child || !parent || parent->expected || child->scope.empty() || parent->scope.empty()) continue;
    if (!inside(parent->scope, child->scope)) continue;
    found_.push_back(context_->metamodel().finding(
        model::Code::W_REFINES_UPWARD,
        child->id + " (in " + model::Scope(child->scope).box().text() + ") refines " + parent->id + ", which is written inside it (in " +
            model::Scope(parent->scope).box().text() + "): the detail stands above what it details",
        r.location, child->id));
  }
}

// A piece answers to a requirement whose home does not hold it: the requirement is written at one place and
// realised outside it (DDEV-1470). The home is the box the requirement is written in (about); holding is read
// from where each piece is written, outward through its scopes, never from the prefix of an id. A requirement
// written at the root holds everything, what nothing realises is no finding, and a system that adopts the
// requirement of another (no box holds both) answers to it as to any artefact. The finding names the box that
// holds the home and every piece that realises it: where the requirement would stand with all of them inside.
void StructureCheck::checkSatisfiesHome() {
  const auto isPiece = [](model::Kind k) {
    switch (k) {
      case model::Kind::Package:
      case model::Kind::Module:
      case model::Kind::Interface:
      case model::Kind::Operation:
      case model::Kind::Class:
      case model::Kind::Enum:
      case model::Kind::Function:
      case model::Kind::Method:
      case model::Kind::Attribute:
      case model::Kind::Operator:
        return true;
      default:
        return false;
    }
  };
  // the boxes a piece is written in, innermost first, the piece itself first when it is a box
  const auto boxesOf = [this](const model::Entity& e) {
    std::vector<std::string> out{e.id};
    for (model::Scope s(e.scope); !s.empty(); s = s.outer()) {
      const std::string box = s.box().text();
      if (out.back() != box) out.push_back(box);
    }
    return out;
  };
  std::map<std::string, std::string> homes;
  model_->index().visitOfKind("about", [&](const model::Relation& r) {  // read in place, not copied (DS-1230)
    const model::Entity* artefact = model_->find(r.from);
    if (artefact && artefact->kind == model::Kind::Requirement) homes.emplace(r.from, r.to);
  });
  struct Outside {
    const model::Entity* piece;
    drift::core::finding::Location location;
  };
  std::map<std::string, std::vector<Outside>> outside;
  std::map<std::string, std::vector<std::vector<std::string>>> realisers;
  model_->index().visitOfKind("satisfies", [&](const model::Relation& r) {  // read in place, not copied (DS-1230)
    const auto home = homes.find(r.to);
    const model::Entity* piece = model_->find(r.from);
    if (home == homes.end() || !piece || piece->expected || !isPiece(piece->kind)) return;
    const auto boxes = boxesOf(*piece);
    realisers[r.to].push_back(boxes);
    if (std::find(boxes.begin(), boxes.end(), home->second) == boxes.end()) outside[r.to].push_back({piece, r.location});
  });
  for (const auto& pair : outside) {
    const std::string& home = homes.at(pair.first);
    // the innermost box around the home that holds every piece that realises the requirement
    std::string common;
    const model::Entity* homeEntity = model_->find(home);
    const std::vector<std::string> around = homeEntity ? boxesOf(*homeEntity) : std::vector<std::string>{home};
    for (const auto& box : around) {
      const auto& all = realisers.at(pair.first);
      if (std::all_of(all.begin(), all.end(),
                      [&](const std::vector<std::string>& b) { return std::find(b.begin(), b.end(), box) != b.end(); })) {
        common = box;
        break;
      }
    }
    // no box holds them all: the pieces lie in another system, which adopts the requirement as any artefact
    if (common.empty()) continue;
    const std::string where = common + " holds it and every piece that realises it";
    for (const auto& o : pair.second)
      found_.push_back(context_->bound(
          context_->metamodel().finding(model::Code::W_SATISFIES_OUTSIDE_HOME,
                                        o.piece->id + " satisfies " + pair.first + ", whose home " + home +
                                            " does not hold it: the requirement is written at one place and realised outside it; " + where,
                                        o.location, o.piece->id),
          {pair.first, home}));  // the requirement and its home, which does not hold the piece; not the box around it (DS-1121)
  }
}

void StructureCheck::checkArtefacts() {
  // W-REQ-NO-VERIFICATION and W-VER-NO-TEST: generated from the driftspec domain (DS-965), W-CST-NO-VERIFICATION too
  // (DS-1108); the loop below keeps the codes not generated yet
  ArtefactChecks::run(*context_, found_);
  std::set<std::string> satisfied;
  std::map<std::string, std::vector<std::string>> refinedBy;
  model_->index().visitOfKind("satisfies", [&](const model::Relation& r) { satisfied.insert(r.to); });  // in place (DS-1230)
  satisfied.insert(model_->satisfiedUnread().begin(), model_->satisfiedUnread().end());                 // by a spec not read (REQ-00961-1)
  model_->index().visitOfKind("refines", [&](const model::Relation& r) { refinedBy[r.to].push_back(r.from); });
  for (const auto& pair : model_->entities()) {
    const model::Entity& e = pair.second;
    if (e.expected) continue;
    const auto status = e.fields.find("status");
    const bool approved = status != e.fields.end() && status->second == "approved";  // a draft owes nothing yet
    std::set<std::string> seen;
    if (e.kind == model::Kind::Requirement && approved && !realised(e.id, satisfied, refinedBy, seen)) {  // DS-429
      found_.push_back(context_->metamodel().finding(model::Code::W_REQ_UNREALISED,
                                                     e.id + " is approved and nothing satisfies it, by itself or through its refinements",
                                                     e.location, e.id));
    }
  }
}

bool StructureCheck::realised(const std::string& requirement, const std::set<std::string>& satisfied,
                              const std::map<std::string, std::vector<std::string>>& refinedBy, std::set<std::string>& seen) const {
  if (satisfied.count(requirement)) return true;
  // the requirements on the way down to this one: met again, a refinement cycle realises nothing (E-REFINES-CYCLE says
  // so); a requirement reached twice by two paths (a diamond) is asked each time
  if (!seen.insert(requirement).second) return false;
  const auto children = refinedBy.find(requirement);
  const bool all = children != refinedBy.end() && !children->second.empty() &&
                   std::all_of(children->second.begin(), children->second.end(),
                               [&](const std::string& child) { return realised(child, satisfied, refinedBy, seen); });
  seen.erase(requirement);
  return all;
}

// approved requirements are verified; a test verification names its tests
void StructureCheck::checkExtensions() {
  std::set<std::string> said;  // the linker may have said it already; a check only reads what it said
  for (const auto& pair : model_->entities()) {
    const model::Entity& e = pair.second;
    if (e.expected && e.has("extension") && !context_->reported().count(e.id) && said.insert(e.id).second) {
      found_.push_back(context_->metamodel().finding(model::Code::W_REF_UNDECLARED,
                                                     metamodel_->nameOf(e.kind) + " " + model::Identity(e.id).diagramName() +
                                                         " is extended with annotations but defined nowhere in the workspace",
                                                     e.location, e.id));
    }
  }
}

}  // namespace check
}  // namespace ds
}  // namespace drift
