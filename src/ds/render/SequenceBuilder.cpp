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

std::map<std::string, std::string> SequenceBuilder::failureOn(const model::SequenceTree& tree, std::vector<query::Taken>& out_steps,
                                                              std::set<std::string>& out_kept) const {
  std::map<std::string, std::string> out;
  std::set<std::string> handlers;
  for (const query::Taken& step : out_steps)
    for (std::string f = tree.frameOf(step.message); !f.empty(); f = tree.frameOf(f))
      if (model_.find(f)->field("kind") == "handler") handlers.insert(f);
  for (const std::string& handler : handlers) {
    out_kept.insert(handler);
    const std::string attempt = tree.frameOf(handler);
    const std::string failure = model_.find(handler)->field("failure");
    // the attempt's own steps on this path, and which of them the model knows can fail so
    std::vector<std::string> own, can;
    for (const query::Taken& step : out_steps) {
      bool inside = false, handled = false;
      for (std::string f = tree.frameOf(step.message); !f.empty() && !inside && !handled; f = tree.frameOf(f)) {
        inside = f == attempt;
        handled = !inside && (model_.find(f)->field("kind") == "handler" || handles(f, failure));
      }
      if (!inside) continue;
      own.push_back(step.message);
      if (mayFail(*model_.find(step.message), failure)) can.push_back(step.message);
    }
    if (can.size() != 1) continue;  // several may, or none is known to: where it fails is not said, so it is not drawn
    bool repeated = false;          // in a loop, the steps after it did happen in an earlier round, and it did not fail then
    for (std::string f = tree.frameOf(can[0]); !f.empty() && f != attempt; f = tree.frameOf(f))
      repeated = repeated || model_.find(f)->field("kind") == "loop";
    if (repeated) continue;
    if (model_.find(can[0])->field("return") != "true") out[can[0]] = failure;
    const std::set<std::string> skipped(std::find(own.begin(), own.end(), can[0]) + 1, own.end());
    out_steps.erase(std::remove_if(out_steps.begin(), out_steps.end(), [&](const query::Taken& t) { return skipped.count(t.message) > 0; }),
                    out_steps.end());
  }
  return out;
}

bool SequenceBuilder::handles(const std::string& frame, const std::string& failure) const {
  for (const std::string& held : model_.index().children(frame)) {
    const model::Entity* h = model_.find(held);
    if (h && h->field("kind") == "handler" && h->field("failure") == failure) return true;
  }
  return false;
}

bool SequenceBuilder::mayFail(const model::Entity& message, const std::string& failure) const {
  if (message.field("fails") == failure) return true;
  for (const auto& call : model_.index().relationsFromOfKind(message.id, "calls")) {
    const model::Entity* called = model_.find(call.to);
    if (!called) continue;
    for (const std::string& name : drift::core::text::splitTrimmed(called->field("escapes"), ','))
      if (name == failure) return true;
  }
  return false;
}

std::string SequenceBuilder::emit(const model::Entity& seq, const std::string& selfLine, const std::string& backLine,
                                  const std::string& path, int depth, std::set<std::string>& stack) {
  const std::string key = model::Identity(seq.id).withScenario(path).text();
  if (stack.empty()) expanded_.clear();  // each subject is drawn whole: what another subject expanded is not "above"
  if (stack.count(key)) return "";       // recursion: a call of what is being drawn is not expanded inside itself
  stack.insert(key);
  expanded_[key] = false;
  const int start = order;
  std::map<std::string, int> firstOrder, lastOrder;  // by frame id
  std::map<std::string, std::map<int, int>> opens;   // by frame id, the row each side of an alt opens at (DS-582)
  bool branched = false;                             // whether a branch has drawn its own answer
  std::string given;                                 // what its last return gives, told by the arrow back
  // a path draws only the messages it takes, and only the frames it cannot tell; every branch otherwise
  std::set<std::string> kept;
  const bool whole = path == query::kEveryBranch;
  // what it takes and where each call goes on: the one walk of a behaviour (DS-130)
  std::vector<query::Taken> steps = query::Walker(model_).steps(seq.id, path, whole ? nullptr : &kept);
  const model::SequenceTree tree(model_, seq.id);  // the frame around each step, where an alt's else begins (DS-172)
  // the path of a handler draws its handler, and stops its attempt at the step that fails, when the model knows one (DIA-03)
  std::map<std::string, std::string> failing;  // step -> the failure it ends with on this path
  if (!whole) failing = failureOn(tree, steps, kept);
  auto drawn = [&](const std::string& frame) { return whole || kept.count(frame); };
  // a frame that holds no message (only prose, or a branch that ends with nothing) still has a row of its own
  // and so does an else if that is the last branch and holds no message: its divider needs a row to stand on (DS-582)
  struct Empty {
    std::string frame;
    int at;    // how many messages come before it
    int side;  // the empty branch, or -1 for a whole frame
  };
  std::vector<Empty> empty;
  // a ref stands closed on a row of its own (DDEV-1701); a frame that holds one is not empty
  auto isRef = [&](const std::string& f) { return model_.find(f)->field("kind") == "ref"; };
  std::vector<std::string> refs;
  std::set<std::string> holdsRef;
  for (const auto& f : tree.frames()) {
    if (!isRef(f)) continue;
    refs.push_back(f);
    for (std::string up = tree.frameOf(f); !up.empty(); up = tree.frameOf(up)) holdsRef.insert(up);
  }
  if (whole) {
    for (const auto& f : tree.frames()) {
      if (isRef(f) || holdsRef.count(f)) continue;
      const int last = static_cast<int>(tree.sides(f).size()) - 1;
      if (tree.first(f).empty()) {
        empty.push_back({f, tree.at(f), -1});
      } else if (last > 0 && !tree.hasElse(f) && tree.firstOf(f, last).empty()) {
        int at = 0;
        for (const auto& m : tree.messages())
          for (std::string up = tree.frameOf(m); !up.empty(); up = tree.frameOf(up))
            if (up == f) at = tree.orderOf(m) + 1;
        empty.push_back({f, at, last});
      }
    }
    std::stable_sort(empty.begin(), empty.end(), [](const Empty& a, const Empty& b) { return a.at < b.at; });
  }
  size_t nextEmpty = 0;
  auto flushEmpty = [&](int before) {
    for (; nextEmpty < empty.size() && empty[nextEmpty].at <= before; ++nextEmpty) {
      const Empty& f = empty[nextEmpty];
      if (f.side >= 0) opens[f.frame].emplace(f.side, order);
      drift::core::render::IrEdge gap = drift::core::render::IrEdge::between(selfLine, selfLine, "message");
      gap.order = order;
      gap.label = "...";
      gap.dashed = true;
      edges.push_back(gap);
      for (std::string id = f.frame; !id.empty(); id = tree.frameOf(id)) {
        if (!firstOrder.count(id)) firstOrder[id] = order;
        lastOrder[id] = order;
      }
      ++order;
    }
  };
  // on a path, a ref is drawn when every frame round it is drawn or entered by a step the path takes
  std::set<std::string> entered;
  for (const query::Taken& taken : steps)
    for (std::string f = tree.frameOf(taken.message); !f.empty(); f = tree.frameOf(f)) entered.insert(f);
  size_t nextRef = 0;
  std::vector<drift::core::render::IrNode> closedRefs;
  auto flushRefs = [&](int before) {
    for (; nextRef < refs.size() && tree.at(refs[nextRef]) <= before; ++nextRef) {
      const model::Entity* ref = model_.find(refs[nextRef]);
      bool onPath = true;
      for (std::string f = tree.frameOf(ref->id); !f.empty() && !whole; f = tree.frameOf(f))
        onPath = onPath && (drawn(f) || entered.count(f));
      if (!onPath) continue;
      drift::core::render::IrNode closed;
      closed.id = ref->id;
      closed.kind = "frame";
      closed.classifier = "ref";
      closed.label = ref->field("story") + (ref->field("story-scenario").empty() ? "" : " / " + ref->field("story-scenario"));
      for (const std::string& lane : drift::core::text::splitTrimmed(ref->field("lanes"), ',')) {
        const auto eq = lane.find('=');
        const std::string name = lane.substr(0, eq), type = eq == std::string::npos ? "" : lane.substr(eq + 1);
        // a name nobody designs stands outside, keyed as its messages key it, so it is the same lifeline
        closed.over.push_back(type.empty() ? lifeline(seq.id + "::" + name, name, "actor") : lineOf(type, name, seq.id));
      }
      if (closed.over.empty()) continue;  // over nothing known: E-REF-UNKNOWN says so
      if (!ref->field("expands").empty()) closed.refs["expands"] = ref->field("expands");
      closed.refs["location"] = ref->location.file + ":" + std::to_string(ref->location.line);
      for (std::string f = tree.frameOf(ref->id); !f.empty(); f = tree.frameOf(f)) {
        if (!drawn(f)) continue;
        if (!firstOrder.count(f)) firstOrder[f] = order;
        opens[f].emplace(tree.sideOf(f, ref->id), order);
        lastOrder[f] = order;
      }
      closed.span = {order, order};
      ++order;
      closedRefs.push_back(closed);  // after the frames round it: of two frames on the same rows, the later is inside
    }
  };
  for (const query::Taken& taken : steps) {
    const model::Entity* m = model_.find(taken.message);
    flushEmpty(tree.orderOf(m->id));
    flushRefs(tree.orderOf(m->id));
    if (m->field("return") == "true") {
      // a return inside a frame ends that branch early: it is drawn, so the frame is never empty
      std::string frame = tree.frameOf(m->id);
      while (!frame.empty() && !drawn(frame)) frame = tree.frameOf(frame);
      const std::string fails = m->field("fails");  // a path that ends failing is drawn wherever it ends (DS-187)
      // the last return: the arrow back tells it. One of an expanded call whose branches have drawn theirs is drawn as they
      // are, since an arrow back that named it would read as the answer whatever the branch (DIA-02)
      const bool last = frame.empty() && fails.empty();
      const bool asBranch = last && branched && stack.size() > 1 && !m->field("result").empty();
      if (last && !branched) given = m->field("result");
      if (backLine.empty() || (last && !asBranch)) continue;
      if (selfLine == backLine && boxLines_.count(selfLine)) continue;  // inside a closed box: nothing crosses
      for (std::string f = frame; !f.empty(); f = tree.frameOf(f)) {
        if (!drawn(f)) continue;
        if (!firstOrder.count(f)) firstOrder[f] = order;
        opens[f].emplace(tree.sideOf(f, m->id), order);
      }
      const std::string value = m->field("result");
      drift::core::render::IrEdge back = drift::core::render::IrEdge::between(selfLine, backLine, "message");
      branched = true;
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
    // who sends is the sender written, a participant like any other, typed or not; the subject when none is (DS-232). A
    // sender the behaviour does not see and nobody designs stands outside: a lifeline of its own drawn as an actor, as
    // the test that tells a story (DDEV-1696), keyed as the same name is when it receives, so a name is one lifeline
    const std::string sender = m->field("from");
    const std::string from = sender.empty() || sender == "self"  ? selfLine
                             : !m->field("from-outside").empty() ? lifeline(seq.id + "::" + sender, sender, "actor")
                                                                 : lineOf(m->field("from-type"), sender, seq.id);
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
          opens[f].emplace(tree.sideOf(f, m->id), before);
          lastOrder[f] = order - 1;
        }
      }
      continue;
    }
    for (std::string f = frame; !f.empty(); f = tree.frameOf(f)) {
      if (!drawn(f)) continue;  // a branch the path takes is drawn inline, without its frame
      if (!firstOrder.count(f)) firstOrder[f] = order;
      opens[f].emplace(tree.sideOf(f, m->id), order);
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
    std::string returned;
    if (goesOn && !again) {
      const int first = order;
      const size_t framesBefore = nodes.size();
      returned = emit(*model_.find(expands), target, from, followed(taken), depth - 1, stack);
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
    const auto failed = failing.find(m->id);
    const std::string result = failed == failing.end() ? m->field("result") : "fail " + failed->second;
    if (!result.empty()) {
      drift::core::render::IrEdge answer = drift::core::render::IrEdge::between(target, from, "message");
      answer.order = order++;
      // the caller's name for it and, of a call drawn expanded, what the path returns (DIA-02)
      answer.label = failed != failing.end() || returned.empty() || returned == result ? result : result + " = " + returned;
      answer.dashed = true;
      edges.push_back(answer);
    }
    for (std::string f = frame; !f.empty(); f = tree.frameOf(f))
      if (drawn(f)) lastOrder[f] = order - 1;  // after any expansion
  }
  flushEmpty(std::numeric_limits<int>::max());
  flushRefs(std::numeric_limits<int>::max());
  for (const auto& f : firstOrder) {
    const model::Entity* fe = model_.find(f.first);
    drift::core::render::IrNode frame;
    frame.id = f.first;
    frame.kind = "frame";
    frame.label = fe->field("kind") == "handler" ? "on " + fe->field("failure") : fe->field("kind") + " " + fe->field("condition");
    frame.classifier = fe->field("kind");
    frame.span = {f.second, lastOrder[f.first]};
    // each branch after the first drawn has its divider, with its condition; a whole behaviour draws an empty else if too,
    // at the row of the next branch that holds something (DS-582)
    const std::vector<std::string> sides = tree.sides(f.first);
    const std::map<int, int>& at = opens[f.first];
    // the first branch is off this path when it holds steps and none is drawn, or when it names a scenario of a chain and
    // holds none; an empty first branch of a plain alt is drawn as ever
    const bool startsLater = !at.empty() && !whole && at.begin()->first > 0 &&
                             (!tree.firstOf(f.first, 0).empty() || (sides.size() > 2 && !tree.scenario(f.first, 0).empty()));
    if (startsLater) {
      const model::Entity* starts = model_.find(sides[static_cast<size_t>(at.begin()->first)]);
      frame.label = starts->name == "else" ? "alt else" : "alt " + starts->field("condition");
    }
    int next = lastOrder[f.first];  // an alt that holds no message has one row, after its dividers
    std::vector<std::pair<int, std::string>> dividers;
    for (int side = static_cast<int>(sides.size()) - 1; side > (startsLater ? at.begin()->first : 0); --side) {
      const model::Entity* branch = model_.find(sides[static_cast<size_t>(side)]);
      const std::string condition = branch->field("condition");
      const bool plainElse = branch->name == "else";  // told by what it is: an else if may say no condition
      const auto opened = at.find(side);
      if (opened == at.end() && (!whole || plainElse)) continue;  // an empty else says nothing, as before
      if (opened != at.end()) next = opened->second;
      dividers.insert(dividers.begin(), {next, plainElse ? "else" : condition.empty() ? "else if" : "else if " + condition});
    }
    frame.dividers = dividers;
    nodes.push_back(frame);
  }
  nodes.insert(nodes.end(), closedRefs.begin(), closedRefs.end());
  // only a body that drew something is "above": one whose steps all stay inside a box drew nothing to point back at
  expanded_[key] = order > start;
  stack.erase(key);  // by the key it was inserted with: one left behind made the subject's answer drawn twice (DS-895)
  return given;
}

}  // namespace render
}  // namespace ds
}  // namespace drift
