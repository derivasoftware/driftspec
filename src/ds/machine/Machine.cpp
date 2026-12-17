#include "drift/ds/machine/Machine.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

#include "drift/core/text/Text.hpp"
#include "drift/ds/machine/Calls.hpp"
#include "drift/ds/machine/Context.hpp"
#include "drift/ds/machine/Jump.hpp"
#include "drift/ds/machine/Senders.hpp"
#include "drift/ds/machine/StateRule.hpp"
#include "drift/ds/machine/Subject.hpp"
#include "drift/ds/machine/WrittenFields.hpp"
#include "drift/ds/model/Identity.hpp"

namespace drift {
namespace ds {
namespace machine {

drift::core::finding::Location Machine::at(const model::Entity& machine, int line) {
  drift::core::finding::Location where = machine.location;
  if (line > 0) {
    where.line = line;
    where.endLine = line;
  }
  return where;
}

void Machine::note(std::vector<std::string>& all, const std::string& name) {
  if (!name.empty() && std::find(all.begin(), all.end(), name) == all.end()) all.push_back(name);
}

Machine::Machine(const model::Model& model, const model::Entity& machine) : model_(model), machine_(machine) {
  for (const auto& r : model_.index().relationsFromOfKind(machine_.id, "behaviour-of")) subject_ = r.to;
  if (subject_.empty()) subject_ = model::Identity(machine_.id).machineSubject().text();
}

std::vector<std::string> Machine::states() const {
  std::vector<std::string> out;
  for (const StateRule& rule : StateRule::of(machine_)) note(out, rule.state);
  note(out, machine_.field("initial"));
  for (const std::string& end : finals()) note(out, end);
  for (const model::WrittenTransition& t : machine_.transitions) {
    note(out, t.from);
    note(out, t.to);
  }
  return out;
}

std::vector<std::string> Machine::rules(const std::string& state) const {
  std::vector<std::string> out;
  for (const StateRule& rule : StateRule::of(machine_))
    if (rule.state == state) out.push_back(rule.text);
  return out;
}

std::vector<std::string> Machine::finals() const {
  std::vector<std::string> out;  // written "A, B": each name, trimmed
  for (const std::string& piece : WrittenFields::pieces(machine_.field("final"), ',')) {
    const std::string name(drift::core::text::trimWhitespace(piece));
    if (!name.empty()) out.push_back(name);
  }
  return out;
}

std::string Machine::initial() const {
  if (!machine_.field("initial").empty()) return machine_.field("initial");
  const std::vector<StateRule> all = StateRule::of(machine_);
  Context defaults;
  for (const StateRule& rule : all) {
    for (const Literal& l : rule.literals) {
      const model::Entity* a = Subject(model_, subject_).attribute(l.name);
      if (a && !a->field("default").empty()) defaults.set(l.name, {a->field("default")});
    }
  }
  std::vector<std::string> starts;
  for (const StateRule& rule : all) {
    Context asks;
    if (Context::allowed(Subject(model_, subject_), rule, &asks) && defaults.within(asks)) note(starts, rule.state);
  }
  return starts.size() == 1 ? starts[0] : "";
}

std::vector<drift::core::finding::Finding> Machine::faults(const model::Metamodel& metamodel) const {
  std::vector<drift::core::finding::Finding> found;
  const model::Entity* owner = model_.find(subject_);
  const std::string who = owner ? owner->name : machine_.name;
  const std::vector<StateRule> all = StateRule::of(machine_);
  std::vector<Context> asks(all.size());
  std::vector<bool> can(all.size(), true);
  for (std::size_t i = 0; i < all.size(); ++i) {
    bool sound = true;  // a rule that names what is not there is said once: it is not held to the others
    for (const Literal& l : all[i].literals) {
      if (l.op.empty()) continue;  // a name alone that the subject does not hold is a condition with a name
      const std::vector<std::string> values = Subject(model_, subject_).values(l.name);
      if (!Subject(model_, subject_).attribute(l.name)) {
        sound = false;
        found.push_back(
            metamodel.finding(model::Code::W_STATE_UNDECLARED,
                              "the state " + all[i].state + " of " + who + " asks " + l.written() + ", and " + who + " holds no " + l.name,
                              at(machine_, all[i].line), machine_.id));
      } else if (!values.empty() && std::find(values.begin(), values.end(), l.value) == values.end()) {
        sound = false;
        found.push_back(metamodel.finding(model::Code::W_STATE_VALUE,
                                          "the state " + all[i].state + " of " + who + " asks " + l.written() + ", and " + l.name +
                                              " is never " + l.value + ": it is one of " + WrittenFields::joined(values, ", "),
                                          at(machine_, all[i].line), machine_.id));
        found.back().bound = {Subject(model_, subject_).attribute(l.name)->id};  // what it reads; StateRules keeps the declared (DS-1121)
      }
    }
    can[i] = Context::allowed(Subject(model_, subject_), all[i], &asks[i]);
    if (!sound) {
      can[i] = false;
    } else if (!can[i]) {
      found.push_back(metamodel.finding(model::Code::W_STATE_IMPOSSIBLE,
                                        "the state " + all[i].state + " of " + who + " can never be: its rule (" + all[i].text +
                                            ") asks two things that exclude each other",
                                        at(machine_, all[i].line), machine_.id));
    }
  }
  for (std::size_t i = 0; i < all.size(); ++i) {
    for (std::size_t j = i + 1; j < all.size(); ++j) {
      if (all[i].state == all[j].state || !can[i] || !can[j]) continue;
      Context both;
      if (!asks[i].together(asks[j], &both)) continue;
      found.push_back(metamodel.finding(model::Code::W_STATE_OVERLAP,
                                        who + " can be " + all[i].state + " and " + all[j].state + " at once: when " + both.told() +
                                            ". The rules of a machine exclude each other",
                                        at(machine_, all[j].line), machine_.id));
    }
  }
  return found;
}

std::vector<std::string> Machine::events() const {
  std::vector<std::string> out;
  for (const Jump& jump : Jump::of(machine_)) note(out, jump.event);
  return out;
}

std::vector<std::string> Machine::targets(const std::string& event, const std::string& from) const {
  std::vector<std::string> out;
  for (const Jump& jump : Jump::of(machine_))
    if (jump.event == event && jump.from == from) note(out, jump.to + (jump.guard.empty() ? "" : " [" + jump.guard + "]"));
  return out;
}

std::vector<std::string> Machine::sources(const std::string& event) const {
  std::vector<std::string> out;
  for (const Jump& jump : Jump::of(machine_))
    if (jump.event == event) note(out, jump.from);
  return out;
}

std::vector<Call> Machine::calls() const {
  std::vector<Call> out;
  const std::vector<Jump> jumps = Jump::of(machine_);
  if (jumps.empty()) return out;
  const std::vector<std::string> everyState = states();
  const Calls walk(model_, subject_, jumps, everyState);
  // only the behaviours that send to its subject can call its events: the model's one list of them, not every
  // behaviour of the model for each machine drawn (DS-938)
  for (const model::Entity* sequence : Senders::over(model_).of(subject_)) walk.of(*sequence, out);
  return out;
}

std::vector<Call> Machine::misfitsOnNamedPaths() const {
  std::vector<Call> out;
  const std::vector<Jump> jumps = Jump::of(machine_);
  if (jumps.empty()) return out;
  const std::vector<std::string> everyState = states();
  const Calls walk(model_, subject_, jumps, everyState);
  for (const auto& pair : model_.entities())
    if (pair.second.kind == model::Kind::Sequence) walk.onNamedPaths(pair.second, out);
  return out;
}

Walked Machine::walked(const Senders& senders) const {
  Walked out;
  const std::vector<Jump> jumps = Jump::of(machine_);
  if (jumps.empty()) return out;
  const std::vector<std::string> everyState = states();
  const Calls walk(model_, subject_, jumps, everyState);
  for (const model::Entity* sequence : senders.of(subject_)) {
    walk.of(*sequence, out.calls);
    walk.onNamedPaths(*sequence, out.misfitsOnNamedPaths);
  }
  return out;
}

}  // namespace machine
}  // namespace ds
}  // namespace drift
