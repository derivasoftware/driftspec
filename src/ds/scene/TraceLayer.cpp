#include <algorithm>
#include <map>
#include <set>

#include "drift/ds/scene/Layers.hpp"

namespace drift {
namespace ds {
namespace scene {

TraceLayer::TraceLayer(const model::Model& model, const drift::core::scene::Map& map) : model_(model), map_(map) {}

// requirements, constraints and use cases, what answers to them and what proves them
void TraceLayer::decorate(drift::core::scene::SceneDocument& out_document) {
  at_.clear();
  verificationAt_.clear();
  requirements(out_document);
  verifications(out_document);
  answers(out_document);
}

// every requirement, constraint and use case, with its contract and outcomes for a use case
void TraceLayer::requirements(drift::core::scene::SceneDocument& out_document) {
  for (const auto& pair : model_.entities()) {
    const model::Entity& e = pair.second;
    if (e.expected) continue;
    if (e.kind != model::Kind::Requirement && e.kind != model::Kind::Constraint && e.kind != model::Kind::UseCase) continue;
    drift::core::scene::Requirement r;
    r.id = e.id;
    r.kind = e.kind == model::Kind::Requirement ? "requirement" : e.kind == model::Kind::Constraint ? "constraint" : "usecase";
    if (e.kind == model::Kind::UseCase) {  // its contract and its outcomes (DS-77)
      const std::string operation = e.field("operation");
      if (!operation.empty()) {
        r.signature = operation + "(";
        for (size_t i = 0; i < e.params.size(); ++i)
          r.signature += (i ? ", " : "") + e.params[i].name + (e.params[i].type.empty() ? "" : ": " + e.params[i].type);
        r.signature += ")";
        const std::string returns = e.field("returns");
        if (!returns.empty()) r.signature += " -> " + returns;
      }
      for (const auto& member : model_.index().members(e.id)) {
        const model::Entity& other = *model_.find(member);
        if (other.kind == model::Kind::Outcome) r.outcomes.push_back({other.name, other.field("returns"), other.field("text")});
      }
      std::stable_sort(r.outcomes.begin(), r.outcomes.end(),
                       [](const drift::core::scene::Outcome& a, const drift::core::scene::Outcome& b) {
                         return a.name == "default" && b.name != "default";
                       });
    }
    r.title = e.field("title");
    r.status = e.field("status");
    r.text = e.field("text");
    if (!e.scope.empty()) r.scope = map_.land(model::Scope(e.scope).box().text());
    at_[r.id] = out_document.requirements.size();
    out_document.requirements.push_back(r);
  }
}

// every verification, with the tests it names
void TraceLayer::verifications(drift::core::scene::SceneDocument& out_document) {
  for (const auto& pair : model_.entities()) {
    const model::Entity& e = pair.second;
    if (e.expected || e.kind != model::Kind::Verification) continue;
    drift::core::scene::Verification v;
    v.id = e.id;
    v.title = e.field("title");
    v.status = e.field("status");
    v.method = e.field("method");
    std::string test;
    for (const char c : e.field("tests") + ",") {  // the tests are written one per line or separated by commas
      if (c == ',' || c == '\n') {
        test.erase(0, test.find_first_not_of(" \t"));
        test.erase(test.find_last_not_of(" \t") + 1);
        if (!test.empty()) v.tests.push_back(test);
        test.clear();
      } else {
        test += c;
      }
    }
    verificationAt_[v.id] = out_document.verifications.size();
    out_document.verifications.push_back(v);
  }
}

// what each refines, binds, realises and proves, and the nodes that answer to it
void TraceLayer::answers(drift::core::scene::SceneDocument& out_document) const {
  for (const auto& r : model_.index().relationsOfKinds({"refines", "inherits", "satisfies", "realises", "verifies", "constrained-by"})) {
    if ((r.kind == "refines" || r.kind == "inherits") && at_.count(r.from)) {  // or the use case it specialises
      out_document.requirements[at_.at(r.from)].parent = r.to;
    } else if (r.kind == "satisfies" && at_.count(r.from) && out_document.requirements[at_.at(r.from)].kind == "usecase") {
      out_document.requirements[at_.at(r.from)].binds.push_back(r.to);
    } else if (r.kind == "realises" && at_.count(r.to)) {  // an interface operation realises a use case
      const std::string node = map_.land(r.from);
      if (!node.empty()) out_document.requirements[at_.at(r.to)].nodes.push_back(node);
    } else if (r.kind == "verifies" && verificationAt_.count(r.from)) {
      out_document.verifications[verificationAt_.at(r.from)].requirements.push_back(r.to);
    } else if ((r.kind == "satisfies" || r.kind == "constrained-by") && at_.count(r.to)) {
      const std::string node = map_.land(r.from);
      auto& nodes = out_document.requirements[at_.at(r.to)].nodes;
      if (!node.empty() && std::find(nodes.begin(), nodes.end(), node) == nodes.end()) nodes.push_back(node);
    }
  }
}

}  // namespace scene
}  // namespace ds
}  // namespace drift
