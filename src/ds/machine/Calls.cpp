#include "drift/ds/machine/Calls.hpp"

#include "drift/ds/model/Paths.hpp"

namespace drift {
namespace ds {
namespace machine {

std::string Calls::named(const model::Entity& sequence) {
  const std::string subject = sequence.field("subject").empty() ? sequence.name : sequence.field("subject");
  return subject + (sequence.field("scenario").empty() ? "" : " / " + sequence.field("scenario"));
}

Calls::May Calls::either(const May& a, const May& b) {
  May out;
  for (const auto& pair : a) {
    const auto other = b.find(pair.first);
    if (other == b.end()) continue;
    out[pair.first] = pair.second;
    out[pair.first].insert(other->second.begin(), other->second.end());
  }
  return out;
}

void Calls::of(const model::Entity& sequence, std::vector<Call>& found) const {
  May may;
  walk(sequence, sequence.id, may, found);
}

void Calls::walk(const model::Entity& sequence, const std::string& holder, May& may, std::vector<Call>& found) const {
  for (const std::string& id : model_.index().children(holder)) {
    const model::Entity* step = model_.find(id);
    if (!step || (step->kind == model::Kind::Frame && step->field("kind") == "handler")) continue;  // its attempt walks it

    if (step->kind == model::Kind::Message) {
      call(sequence, *step, may, found);
    } else if (step->kind == model::Kind::Frame) {
      walkFrame(sequence, id, may, found);
    }
  }
}

void Calls::walkFrame(const model::Entity& sequence, const std::string& id, May& may, std::vector<Call>& found) const {
  std::vector<std::string> sides;
  std::vector<std::string> handlers;
  for (const std::string& side : model_.index().children(id)) {
    const model::Entity* branch = model_.find(side);
    if (branch && branch->kind == model::Kind::Frame && branch->field("kind") == "branch") sides.push_back(side);
    if (branch && branch->kind == model::Kind::Frame && branch->field("kind") == "handler") handlers.push_back(side);
  }
  May after = may;          // it may not happen
  if (!handlers.empty()) {  // an attempt: its steps, or one of its handlers after any step that failed (DS-826)
    May tried = may;
    attempted(sequence, id, tried);
    May done = may;
    walk(sequence, id, done, found);
    after = done;
    for (const std::string& handler : handlers) {
      May handled = tried;
      walk(sequence, handler, handled, found);
      after = either(after, handled);
    }
  } else if (sides.size() > 1) {
    for (std::size_t i = 0; i < sides.size(); ++i) {
      May side = may;
      walk(sequence, sides[i], side, found);
      after = i == 0 ? side : either(after, side);  // one of its sides happens
    }
    // a chain of else if with no plain else: none of its sides may happen (DS-582)
    if (model_.find(sides.back())->name != "else") after = either(after, may);
  } else {
    May inside = may;
    walk(sequence, id, inside, found);
    // a group always happens (DDEV-1697); a loop or an opt may not
    after = model_.find(id)->field("kind") == "group" ? inside : either(may, inside);
  }
  may = after;
}

bool Calls::leadsTo(const model::Entity& frame, const std::string& scenario) const {
  if (frame.field("scenario") == scenario) return true;
  for (const std::string& id : model_.index().children(frame.id)) {
    const model::Entity* inner = model_.find(id);
    if (inner && inner->kind == model::Kind::Frame && leadsTo(*inner, scenario)) return true;
  }
  return false;
}

void Calls::onNamedPaths(const model::Entity& sequence, std::vector<Call>& found) const {
  std::set<std::string> scenarios;
  for (const std::string& id : model_.index().members(sequence.id)) {
    const model::Entity* frame = model_.find(id);
    if (frame && frame->kind == model::Kind::Frame && !frame->field("scenario").empty()) scenarios.insert(frame->field("scenario"));
  }
  for (const std::string& scenario : scenarios) {
    May may;
    std::vector<Call> made;
    walkPath(sequence, sequence.id, scenario, may, made);
    for (Call& call : made) {
      if (call.fits) continue;
      call.behaviour += " / " + scenario;
      found.push_back(call);
    }
  }
}

void Calls::attempted(const model::Entity& sequence, const std::string& id, May& may) const {
  std::vector<Call> inside;  // what does not fit here is said of the behaviour, not of this path
  for (const std::string& step : model_.index().children(id)) {
    const model::Entity* e = model_.find(step);
    if (!e || (e->kind == model::Kind::Frame && e->field("kind") == "handler")) continue;
    May after = may;
    if (e->kind == model::Kind::Message) {
      if (e->field("return") == "true") return;
      call(sequence, *e, after, inside);
    } else if (e->kind == model::Kind::Frame) {
      walkFrame(sequence, step, after, inside);
    }
    may = either(may, after);  // the failure came before it, or after
  }
}

bool Calls::walkPath(const model::Entity& sequence, const std::string& holder, const std::string& scenario, May& may,
                     std::vector<Call>& found) const {
  for (const std::string& id : model_.index().children(holder)) {
    const model::Entity* step = model_.find(id);
    if (!step) continue;
    if (step->kind == model::Kind::Message) {
      if (step->field("return") == "true") return false;  // the path ends here
      call(sequence, *step, may, found);
    } else if (step->kind == model::Kind::Frame && leadsTo(*step, scenario)) {
      std::string taken = id;  // of an alt the side that leads there, of an attempt the handler
      bool handled = false;
      for (const std::string& side : model_.index().children(id)) {
        const model::Entity* inner = model_.find(side);
        if (!inner || inner->kind != model::Kind::Frame || !leadsTo(*inner, scenario)) continue;
        handled = inner->field("kind") == "handler";
        if (handled || inner->field("kind") == "branch") taken = side;
      }
      if (handled) attempted(sequence, id, may);
      if (!walkPath(sequence, taken, scenario, may, found)) return false;
    } else if (step->kind == model::Kind::Frame) {
      May after = may;  // it may not happen, and what is wrong inside it is said of the behaviour, not of this path
      std::vector<Call> inside;
      walkFrame(sequence, id, after, inside);
      may = after;
    }
  }
  return true;
}

void Calls::call(const model::Entity& sequence, const model::Entity& m, May& may, std::vector<Call>& found) const {
  if (m.field("return") == "true" || m.field("op").empty()) return;
  const std::string receiver = m.field("to");
  const model::Paths paths(model_);
  if ((receiver == "self" ? paths.holderOf(sequence.id) : m.field("type")) != subject_) return;
  std::string event = m.field("op");
  if (event.rfind("::") != std::string::npos) event = event.substr(event.rfind("::") + 2);
  std::set<std::string> targets;
  for (const Jump& jump : jumps_)
    if (jump.event == event) targets.insert(jump.to);
  if (targets.empty()) return;  // no event of the machine: it moves nothing
  const auto known = may.find(receiver);
  const std::set<std::string> now = known == may.end() ? std::set<std::string>(states_.begin(), states_.end()) : known->second;
  std::set<std::string> next;
  for (const Jump& jump : jumps_) {
    if (jump.event != event || !now.count(jump.from)) continue;
    next.insert(jump.to);
    if (!jump.guard.empty()) next.insert(jump.from);  // the guard may not hold: it stays
  }
  Call made{named(sequence), m.id, receiver, event, {}, !next.empty()};
  for (const std::string& state : states_)  // in the order the machine writes its states
    if (now.count(state)) made.from.push_back(state);
  found.push_back(made);
  may[receiver] = next.empty() ? targets : next;  // a call that does not fit: go on as if it had been made
}

}  // namespace machine
}  // namespace ds
}  // namespace drift
