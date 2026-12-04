#include "drift/ds/render/SequenceBuilder.hpp"

#include <algorithm>
#include <limits>

#include "drift/core/text/Text.hpp"
#include "drift/ds/model/SequenceTree.hpp"
#include "drift/ds/query/Walk.hpp"

namespace drift {
namespace ds {
namespace render {

std::string SequenceBuilder::closedAround(const std::string& typeId) const {
  if (typeId.empty()) return "";
  const std::string box = cut_.standsFor(typeId);
  return cut_.closed(box) ? box : "";  // a module that runs functions is a closed box itself
}

std::string SequenceBuilder::boxLine(const std::string& box) {
  boxLines_.insert(box);
  const model::Entity* e = model_.find(box);
  return lifeline(box, box.substr(box.find_last_of('@') == std::string::npos ? 0 : box.find_last_of('@') + 1),
                  e && e->kind == model::Kind::Package ? "package" : "namespace", box);
}

std::string SequenceBuilder::lineOf(const std::string& typeId, const std::string& name, const std::string& behaviour) {
  const std::string box = closedAround(typeId);
  if (!box.empty()) return boxLine(box);
  const model::Entity* type = typeId.empty() ? nullptr : model_.find(typeId);
  if (type && (type->kind == model::Kind::Package || type->kind == model::Kind::Module)) {
    return lifeline(typeId, type->name, type->kind == model::Kind::Package ? "package" : "namespace", typeId);
  }
  const std::string typeName = typeId.empty() ? "?" : model::Identity(typeId).lastName();  // an interface has no ::
  // two objects of one type are two lifelines: keyed by the name in the context, not by the type alone; a
  // participant named as what it is (an interface, a class) says it once
  return lifeline(typeId.empty() ? behaviour + "::" + name : typeId + "|" + name, name == typeName ? name : name + ": " + typeName,
                  "participant", typeId);
}

// a call that names no scenario is drawn into whole, every branch with its frames, as the behaviour is when it is the
// diagram's subject; one that names a scenario, along that path (DS-585, REQ-00065-1 revision 2). Elsewhere, a tour of the
// viewer or an exit code, an unnamed call still follows the default path.
std::string SequenceBuilder::followed(const query::Taken& taken) {
  return taken.nextPath.empty() ? std::string(query::kEveryBranch) : taken.nextPath;
}

bool SequenceBuilder::followed(const std::string& behaviour, int depth) const {
  return cut_.follows(model::Identity(behaviour).subject().text(), depth);
}

std::string SequenceBuilder::lifeline(const std::string& key, const std::string& label, const std::string& classifier,
                                      const std::string& typeId) {
  auto it = lifelineOf_.find(key);
  if (it != lifelineOf_.end()) return it->second;
  drift::core::render::IrNode node;
  node.id = key;
  node.kind = "lifeline";
  node.label = label;
  node.classifier = classifier;
  if (!typeId.empty()) {
    node.href = "#" + typeId;  // a page that also shows the class diagram lands on the class
    node.title = typeId;
    const model::Entity* type = model_.find(typeId);
    if (type && !type->location.file.empty()) node.refs["location"] = type->location.file + ":" + std::to_string(type->location.line);
  }
  nodes.push_back(node);
  lifelineOf_[key] = key;
  typeOf_[key] = typeId;
  return key;
}

std::string SequenceBuilder::shortName(const std::string& id) {
  const auto at = id.rfind("::");
  return at == std::string::npos ? id : id.substr(at + 2);
}

void SequenceBuilder::emit(const model::Entity& seq, const std::string& selfLine, const std::string& backLine, const std::string& path,
                           int depth, std::set<std::string>& stack) {
  const std::string key = model::Identity(seq.id).withScenario(path).text();
  if (stack.empty()) expanded_.clear();  // each subject is drawn whole: what another subject expanded is not "above"
  if (stack.count(key)) return;          // recursion: a call of what is being drawn is not expanded inside itself
  stack.insert(key);
  expanded_[key] = false;
  const int start = order;
  std::map<std::string, int> firstOrder, lastOrder, elseOrder;  // by frame id
  // a path draws only the messages it takes, and only the frames it cannot tell; every branch otherwise
  std::set<std::string> kept;
  const bool whole = path == query::kEveryBranch;
  // what it takes and where each call goes on: the one walk of a behaviour (DS-130)
  const std::vector<query::Taken> steps = query::Walker(model_).steps(seq.id, path, whole ? nullptr : &kept);
  const model::SequenceTree tree(model_, seq.id);  // the frame around each step, where an alt's else begins (DS-172)
  auto drawn = [&](const std::string& frame) { return whole || kept.count(frame); };
  // a frame that holds no message (only prose, or a branch that ends with nothing) still has a row of its own
  std::vector<const model::Entity*> empty;
  if (whole) {
    for (const auto& f : tree.frames())
      if (tree.first(f).empty()) empty.push_back(model_.find(f));
    std::stable_sort(empty.begin(), empty.end(),
                     [&tree](const model::Entity* a, const model::Entity* b) { return tree.at(a->id) < tree.at(b->id); });
  }
  size_t nextEmpty = 0;
  auto flushEmpty = [&](int before) {
    for (; nextEmpty < empty.size() && tree.at(empty[nextEmpty]->id) <= before; ++nextEmpty) {
      const model::Entity& f = *empty[nextEmpty];
      drift::core::render::IrEdge gap = drift::core::render::IrEdge::between(selfLine, selfLine, "message");
      gap.order = order;
      gap.label = "...";
      gap.dashed = true;
      edges.push_back(gap);
      for (std::string id = f.id; !id.empty(); id = tree.frameOf(id)) {
        if (!firstOrder.count(id)) firstOrder[id] = order;
        lastOrder[id] = order;
      }
      ++order;
    }
  };
  for (const query::Taken& taken : steps) {
    const model::Entity* m = model_.find(taken.message);
    flushEmpty(tree.orderOf(m->id));
    if (m->field("return") == "true") {
      // a return inside a frame ends that branch early: it is drawn, so the frame is never empty
      std::string frame = tree.frameOf(m->id);
      while (!frame.empty() && !drawn(frame)) frame = tree.frameOf(frame);
      const std::string fails = m->field("fails");                         // a path that ends failing is drawn wherever it ends (DS-187)
      if (backLine.empty() || (frame.empty() && fails.empty())) continue;  // the last return: the arrow back tells it
      if (selfLine == backLine && boxLines_.count(selfLine)) continue;     // inside a closed box: nothing crosses
      for (std::string f = frame; !f.empty(); f = tree.frameOf(f)) {
        if (!drawn(f)) continue;
        if (!firstOrder.count(f)) firstOrder[f] = order;
        if (tree.elseOf(f) == m->id) elseOrder[f] = order;
      }
      const std::string value = m->field("result");
      drift::core::render::IrEdge back = drift::core::render::IrEdge::between(selfLine, backLine, "message");
      back.order = order++;
      back.label = !fails.empty() ? "fail " + fails : value.empty() ? "return" : "return " + value;
      back.dashed = true;
      edges.push_back(back);
      for (std::string f = frame; !f.empty(); f = tree.frameOf(f)) {
        if (drawn(f)) lastOrder[f] = order - 1;
      }
      continue;
    }
    const std::string to = m->field("to");
    const std::string typeId = m->field("type");
    // who sends is the sender written, a participant like any other; the subject when none is (DS-232)
    const std::string sender = m->field("from");
    const std::string from =
        sender.empty() || sender == "self" || m->field("from-type").empty() ? selfLine : lineOf(m->field("from-type"), sender, seq.id);
    std::string target = selfLine;
    const std::string box = closedAround(typeId);
    // a call on self from a method drawn on an object's lifeline (server: pool_server) stays on that lifeline: it is
    // the same object, not a second one of its class (DS-585)
    const auto selfType = typeOf_.find(selfLine);
    const bool sameObject = typeId == selfLine || (selfType != typeOf_.end() && selfType->second == typeId);
    if (to == "self" && box.empty() && !typeId.empty() && !sameObject) {
      // a function of another module (or of the class's module, called from a method) runs on that module's lifeline
      target = lifeline(typeId, shortName(typeId.substr(typeId.find_last_of('@') == std::string::npos ? 0 : typeId.find_last_of('@') + 1)),
                        "participant", typeId);
    } else if (to != "self" || !box.empty()) {
      target = lineOf(typeId, to, seq.id);  // what a closed box holds, the box stands for
    }
    const std::string frame = tree.frameOf(m->id);
    const std::string& entered = taken.next;
    const bool goesOn = !entered.empty() && followed(entered, depth);
    if (target == from && boxLines_.count(from)) {
      // both ends have the same representative: the message is internal and is not drawn. What it calls may
      // still cross, so it is followed like any other, and a frame is drawn around what crosses inside it
      const int before = order;
      if (goesOn && !expanded_.count(model::Identity(entered).withScenario(followed(taken)).text()))  // inside a box: nothing to mark
        emit(*model_.find(entered), target, from, followed(taken), depth - 1, stack);
      if (order > before) {
        for (std::string f = frame; !f.empty(); f = tree.frameOf(f)) {
          if (!drawn(f)) continue;
          if (!firstOrder.count(f)) firstOrder[f] = before;
          if (tree.elseOf(f) == m->id) elseOrder[f] = before;
          lastOrder[f] = order - 1;
        }
      }
      continue;
    }
    for (std::string f = frame; !f.empty(); f = tree.frameOf(f)) {
      if (!drawn(f)) continue;  // a branch the path takes is drawn inline, without its frame
      if (!firstOrder.count(f)) firstOrder[f] = order;
      if (tree.elseOf(f) == m->id) elseOrder[f] = order;
    }
    const int row = order++;
    drift::core::render::IrEdge edge = drift::core::render::IrEdge::between(from, target, "message");
    edge.order = row;
    // a message to a closed box says which of its children takes it
    edge.label = (box.empty() || box == typeId ? "" : model::Identity(typeId).lastName() + "::") + m->field("op") + "(" + m->field("args") +
                 ")" + (m->field("scenario").empty() ? "" : " / " + m->field("scenario"));
    std::map<std::string, std::string> refs = {{"location", m->location.file + ":" + std::to_string(m->location.line)}};
    const std::string& expands = taken.next;
    std::string title;
    if (!typeId.empty()) title = typeId + "::" + m->field("op");
    const std::string change = m->field("change");  // a diff marks messages too
    if (!change.empty()) {
      refs["change"] = change;
      const std::string detail = m->field("change-detail");
      title = change + (detail.empty() ? "" : ": " + detail) + (title.empty() ? "" : "\n" + title);
    }
    if (!expands.empty()) {
      refs["expands"] = expands;
      title += (title.empty() ? "" : "\n") + std::string(goesOn ? "expanded below: " : "expands to: ") + model_.find(expands)->name;
      if (!goesOn) edge.href = "#" + expands;  // a page that also shows the child lands on it
    }
    // a callee expanded at an earlier call is not drawn again: the call says so (DIA-08), and the drawing grows with
    // the calls, not with their copies
    const auto seen = goesOn ? expanded_.find(model::Identity(expands).withScenario(followed(taken)).text()) : expanded_.end();
    const bool again = seen != expanded_.end();
    if (again && seen->second) {
      edge.label += " (as above)";
      title += "\nexpanded above: " + model_.find(expands)->name;
    }
    edge.title = title;
    const size_t at = edges.size();
    edges.push_back(edge);
    if (goesOn && !again) {
      const int first = order;
      const size_t framesBefore = nodes.size();
      emit(*model_.find(expands), target, from, followed(taken), depth - 1, stack);
      if (order > first) {
        refs["span"] = std::to_string(first) + "-" + std::to_string(order - 1);  // the rows the expansion occupies
        // the callee's body in a frame that names it, so where it starts and ends is drawn, not guessed (DS-713); listed
        // before the callee's own frames, it holds one that spans the same rows
        drift::core::render::IrNode body;
        body.id = m->id + "|expanded";
        body.kind = "frame";
        body.classifier = "call";
        body.label = "call " + model_.find(expands)->name;
        body.span = {first, order - 1};
        nodes.insert(nodes.begin() + static_cast<std::ptrdiff_t>(framesBefore), body);
      }
    }
    edges[at].refs = refs;
    const std::string result = m->field("result");
    if (!result.empty()) {
      drift::core::render::IrEdge answer = drift::core::render::IrEdge::between(target, from, "message");
      answer.order = order++;
      answer.label = result;
      answer.dashed = true;
      edges.push_back(answer);
    }
    for (std::string f = frame; !f.empty(); f = tree.frameOf(f))
      if (drawn(f)) lastOrder[f] = order - 1;  // after any expansion
  }
  flushEmpty(std::numeric_limits<int>::max());
  for (const auto& f : firstOrder) {
    const model::Entity* fe = model_.find(f.first);
    drift::core::render::IrNode frame;
    frame.id = f.first;
    frame.kind = "frame";
    frame.label = fe->field("kind") == "handler" ? "on " + fe->field("failure") : fe->field("kind") + " " + fe->field("condition");
    frame.classifier = fe->field("kind");
    frame.span = {f.second, lastOrder[f.first]};
    if (elseOrder.count(f.first)) frame.dividers = {{elseOrder[f.first], "else"}};
    nodes.push_back(frame);
  }
  // only a body that drew something is "above": one whose steps all stay inside a box drew nothing to point back at
  expanded_[key] = order > start;
  stack.erase(key);  // the calls being drawn, not those drawn
}

}  // namespace render
}  // namespace ds
}  // namespace drift
