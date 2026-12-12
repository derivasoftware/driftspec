#include <functional>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <utility>
#include <vector>

#include "Shared.hpp"
#include "drift/ds/check/Evaluator.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/check/UseCaseChecks.hpp"
#include "drift/ds/machine/Machine.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/Paths.hpp"
#include "drift/ds/model/WrittenType.hpp"

namespace drift {
namespace ds {
namespace check {

std::string UseCaseContracts::name() const { return "usecases"; }

std::vector<std::string> UseCaseContracts::needs() const {
  // what ContractCheck needed: the expansions behaviour typing made, over the links the linker made, and what
  // escapes each operation
  return {"linker", "behaviour", "failures"};
}

UseCaseContracts::UseCaseContracts(const Context& context)
    : context_(&context), model_(&context.model()), metamodel_(&context.metamodel()), resolver_(&context.resolver()) {}

std::vector<drift::core::finding::Finding> UseCaseContracts::check() {
  found_.clear();
  checkUseCases();
  std::vector<drift::core::finding::Finding> out;
  out.swap(found_);
  return out;
}

// A use case is a contract (DS-77): what goes in, what comes out, the outcomes it ends in. A
// specific one keeps its base's signature and outcomes; an interface operation that realises it
// takes and returns the same and handles every outcome as a scenario of its behaviour; a scenario
// no outcome names is behaviour no use case asked for.
void UseCaseContracts::checkUseCases() {
  const model::Paths paths(*model_);
  const auto isUseCase = [this](const std::string& id) {
    const model::Entity* e = model_->find(id);
    return e && !e->expected && e->kind == model::Kind::UseCase;
  };
  std::map<std::string, std::string> base;
  std::map<std::string, std::vector<model::Relation>> realisedBy;  // copies: the index answers with copies
  model_->index().visitAll([&](const model::Relation& r) {  // read in place, not copied: the walk changes nothing in the model (DS-735)
    const model::Entity* from = model_->find(r.from);
    if (!from) return;
    if (r.kind == "inherits" && from->kind == model::Kind::UseCase) {
      if (isUseCase(r.to))
        base[r.from] = r.to;
      else
        found_.push_back(
            context_->bound(context_->metamodel().finding(model::Code::W_USECASE_UNDECLARED,
                                                          r.from + " specialises '" + r.to + "', which is not a use case of the workspace",
                                                          r.location, r.from),
                            {r.to}));  // what it names, when declared as another kind (DS-1121)
    } else if (r.kind == "realises" && from->kind == model::Kind::Operation) {
      if (isUseCase(r.to))
        realisedBy[r.to].push_back(r);
      else
        found_.push_back(
            context_->bound(context_->metamodel().finding(model::Code::W_USECASE_UNDECLARED,
                                                          r.from + " realises '" + r.to + "', which is not a use case of the workspace",
                                                          r.location, r.from),
                            {r.to}));  // what it names, when declared as another kind (DS-1121)
    }
  });
  // the chain of a use case up to its most generic, never round a cycle
  const auto chain = [&base](const std::string& id) {
    std::vector<std::string> out{id};
    std::set<std::string> seen{id};
    for (auto it = base.find(id); it != base.end() && seen.insert(it->second).second; it = base.find(it->second)) out.push_back(it->second);
    return out;
  };
  const auto outcomes = [this, &chain](const std::string& id) {
    std::set<std::string> out;
    for (const auto& uc : chain(id))
      for (const auto& member : model_->index().members(uc)) {
        const model::Entity& held = *model_->find(member);
        if (held.kind == model::Kind::Outcome) out.insert(held.name);
      }
    return out;
  };
  const auto contract = [this, &chain](const std::string& id) -> const model::Entity* {  // the nearest that writes a signature
    for (const auto& uc : chain(id)) {
      const model::Entity* e = model_->find(uc);
      if (e && e->fields.count("operation")) return e;
    }
    return nullptr;
  };
  // a type as the idea it commits to, as W-INTERFACE-SIGNATURE reads it: the whole written type, never the name after
  // its last :: (DS-1105: vector<string> and set<string> both read "string>")
  const auto idea = [](const std::string& text) { return model::WrittenType(text).idea(); };
  const auto signature = [&idea](const model::Entity& e) {
    std::string out = "(";
    for (size_t i = 0; i < e.params.size(); ++i) out += (i ? ", " : "") + idea(e.params[i].type);
    const auto returns = e.fields.find("returns");
    return out + ")" + (returns == e.fields.end() ? std::string() : " -> " + idea(returns->second));
  };
  for (const auto& pair : base) {  // a specific use case keeps the contract of its base
    const model::Entity* own = model_->find(pair.first);
    const model::Entity* inherited = contract(pair.second);
    if (own && inherited && own->fields.count("operation") && signature(*own) != signature(*inherited)) {
      found_.push_back(context_->metamodel().finding(
          model::Code::W_USECASE_SIGNATURE,
          pair.first + " specialises " + pair.second + " but takes and gives " + signature(*own) + ", not " + signature(*inherited),
          own->location, pair.first));
      found_.back() = context_->bound(std::move(found_.back()), {pair.second});  // the base whose contract it breaks (DS-1121)
    }
  }
  // every frame by the subject of the sequence it lies in, and every scenario written apart by its behaviour: one walk
  // of the model, not two per realising operation (DS-927); the model's order is identity order, kept in each list
  std::map<std::string, std::vector<const model::Entity*>> framesOf;
  std::map<std::string, std::vector<const model::Entity*>> scenariosOf;
  if (!realisedBy.empty()) {
    for (const auto& other : model_->entities()) {
      const model::Entity& e = other.second;
      if (e.kind == model::Kind::Frame) {
        framesOf[model::Identity(e.id).subject().text()].push_back(&e);
      } else if (e.kind == model::Kind::Sequence && !model::Identity(e.id).scenario().empty()) {
        scenariosOf[model::Identity(model::Identity(e.id).subject().text()).sequence().text()].push_back(&e);
      }
    }
  }
  for (const auto& pair : realisedBy) {
    const model::Entity* promised = contract(pair.first);
    const std::set<std::string> ends = outcomes(pair.first);
    for (const model::Relation& r : pair.second) {
      const model::Entity* op = model_->find(r.from);
      if (promised && signature(*op) != signature(*promised)) {
        found_.push_back(context_->metamodel().finding(
            model::Code::W_USECASE_SIGNATURE,
            op->id + " realises " + pair.first + " but takes and gives " + signature(*op) + ", not " + signature(*promised), r.location,
            op->id));
        found_.back() = context_->bound(std::move(found_.back()), {pair.first});  // the use case it realises (DS-1121)
      }
      const std::string behaviour = model::Identity(op->id).sequence().text();
      for (const auto& end : ends) {
        if (end == "default" || model_->find(model::Identity(behaviour).withScenario(end).text()) || paths.hasScenario(behaviour, end))
          continue;
        found_.push_back(context_->metamodel().finding(
            model::Code::W_USECASE_OUTCOME_UNHANDLED,
            op->id + " realises " + pair.first + " and has no scenario for its outcome '" + end + "'", r.location, op->id));
      }
      // the frames and the scenarios written apart of this operation's behaviour, looked up in the two maps made in one
      // walk before the operations, in identity order (DS-927)
      static const std::vector<const model::Entity*> none;
      const auto framesAt = framesOf.find(op->id);
      const auto scenariosAt = scenariosOf.find(behaviour);
      const std::vector<const model::Entity*>& frames = framesAt == framesOf.end() ? none : framesAt->second;
      const std::vector<const model::Entity*>& scenarios = scenariosAt == scenariosOf.end() ? none : scenariosAt->second;
      std::set<std::string> said;                  // each scenario once, however many branches carry its name
      for (const model::Entity* frame : frames) {  // a scenario named on a branch that no outcome names (DS-810)
        const model::Entity& f = *frame;
        const std::string& scenario = f.field("scenario");
        if (scenario.empty() || ends.count(scenario) || !said.insert(scenario).second) continue;
        found_.push_back(context_->metamodel().finding(model::Code::W_SCENARIO_NO_OUTCOME,
                                                       op->id + " handles '" + scenario + "', and " + pair.first + " names no such outcome",
                                                       f.location, op->id));
        found_.back() = context_->bound(std::move(found_.back()), {pair.first});  // the use case with no such outcome (DS-1121)
      }
      for (const model::Entity* s : scenarios) {  // a scenario written apart that no outcome names
        const std::string scenario = s->id.substr(behaviour.size() + 1);
        if (!ends.count(scenario)) {
          found_.push_back(context_->metamodel().finding(
              model::Code::W_SCENARIO_NO_OUTCOME, op->id + " handles '" + scenario + "', and " + pair.first + " names no such outcome",
              s->location, op->id));
          found_.back() = context_->bound(std::move(found_.back()), {pair.first, s->id});  // the use case, the scenario (DS-1121)
        }
      }
    }
  }
  UseCaseChecks::run(*context_, found_);  // W-USECASE-UNREALISED: generated from the driftspec domain (DS-596)
}

}  // namespace check
}  // namespace ds
}  // namespace drift
