#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <vector>

#include "Shared.hpp"
#include "drift/ds/check/Evaluator.hpp"
#include "drift/ds/check/LanguageChecks.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

std::string Derivation::name() const { return "derivation"; }

std::vector<std::string> Derivation::needs() const {
  // the members and boxes the linker settled; nothing it derives is read by the steps before it
  return {"linker"};
}

Derivation::Derivation(Context& context) : context_(&context), model_(&context.model()), resolver_(&context.resolver()) {}

std::vector<drift::core::finding::Finding> Derivation::run() {
  classify();
  // W-LANGUAGE-UNKNOWN, generated from the driftspec domain (DS-596): judged on what each box writes, before the
  // fill-down below holds a container's language in the boxes it holds
  std::vector<drift::core::finding::Finding> languages;
  LanguageChecks::run(*context_, languages);
  for (const auto& f : languages) context_->report(f);
  fillLanguages();
  return context_->take();
}

// abstract / value and the operator families are derived, never written (R14, R17)
void Derivation::classify() {
  std::vector<std::string> classes;
  for (const auto& pair : model_->entities()) {
    if (pair.second.kind == model::Kind::Class && !pair.second.expected) classes.push_back(pair.first);
  }
  for (const auto& id : classes) {
    int methods = 0, abstractMethods = 0, attributes = 0;
    // what the class declares, by the index of each scope's members: no pass over the model per class (DS-375)
    for (const auto& member : model_->index().members(id)) {
      const model::Entity& m = *model_->find(member);
      // a constructor, a destructor and a static method are no part of the contract (DS-143)
      if (m.kind == model::Kind::Method && !m.has("constructor") && !m.has("destructor") && !m.has("static")) {
        ++methods;
        if (m.has("abstract")) ++abstractMethods;
      } else if (m.kind == model::Kind::Attribute && !m.has("static")) {
        ++attributes;
      }
    }
    const model::Entity* cls = model_->find(id);
    std::vector<std::string> stereotypes;
    if (cls->has("dataclass")) stereotypes.push_back("value");
    if (abstractMethods > 0) stereotypes.push_back("abstract");  // all of them or some: an abstract class (DS-301)
    const auto ops = cls->fields.find("operators");
    if (ops != cls->fields.end()) {
      for (const auto& item : splitTrimmed(ops->second, ',')) {
        if (item == "==" || item == "!=") {
          if (std::find(stereotypes.begin(), stereotypes.end(), "equatable") == stereotypes.end()) stereotypes.push_back("equatable");
        } else if (item == "ordered") {
          stereotypes.push_back("ordered");
        } else if (item == "hash") {
          stereotypes.push_back("hashable");
        } else if (item == "print") {
          stereotypes.push_back("printable");
        }
      }
    }
    if (!stereotypes.empty()) model_->annotate(id, "stereotypes", join(stereotypes, ", "));
  }
}

// A package or a module says what its code is written in, or holds the language of the box around
// it: the field is filled down, so a reader of the model finds it on every package and module. Any
// language may be said (DS-584); a name that is none, a misspelling of a known one, or two at once
// (two declarations of a reopened box), is a finding.
void Derivation::fillLanguages() {
  std::map<std::string, std::string> parent;
  model_->index().visitOfKind("contains", [&](const model::Relation& r) {  // read in place (DS-735)
    const model::Entity* from = model_->find(r.from);
    const model::Entity* to = model_->find(r.to);
    if (from && to && (to->kind == model::Kind::Package || to->kind == model::Kind::Module)) parent[r.to] = r.from;
  });
  std::vector<std::string> boxes;
  for (const auto& pair : model_->entities())
    if (pair.second.kind == model::Kind::Package || pair.second.kind == model::Kind::Module) boxes.push_back(pair.first);
  std::map<std::string, std::string> own;
  for (const auto& id : boxes) {
    const model::Entity& e = *model_->find(id);
    const auto written = e.fields.find("language");
    if (written == e.fields.end() || written->second.empty()) continue;
    std::set<std::string> said;
    for (const auto& item : splitTrimmed(written->second, ',')) said.insert(item);
    own[e.id] = *said.begin();  // two at once is W-LANGUAGE-UNKNOWN (LanguageChecks); the first is held down
  }
  for (const auto& id : boxes) {
    std::set<std::string> seen;
    for (std::string at = id; !at.empty() && seen.insert(at).second; at = parent.count(at) ? parent.at(at) : "") {
      const auto it = own.find(at);
      if (it == own.end()) continue;
      model_->annotate(id, "language", it->second);
      break;
    }
  }
}

}  // namespace check
}  // namespace ds
}  // namespace drift
