#include <algorithm>
#include <deque>

#include "drift/core/text/Text.hpp"
#include "drift/ds/axis/Cut.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Paths.hpp"
#include "drift/ds/query/CallTree.hpp"
#include "drift/ds/query/Callers.hpp"
#include "drift/ds/query/Calls.hpp"
#include "drift/ds/query/ClassBoxes.hpp"
#include "drift/ds/query/Filter.hpp"
#include "drift/ds/query/Pattern.hpp"
#include "drift/ds/query/Walk.hpp"

namespace drift {
namespace ds {
namespace query {

using drift::core::text::splitTrimmed;

// ---- class diagrams --------------------------------------------------------------------------

ClassFilter::ClassFilter(const model::Metamodel& metamodel, std::vector<std::string> include, std::vector<std::string> exclude,
                         int neighbours, std::string cutOf)
    : metamodel_(metamodel),
      include_(std::move(include)),
      exclude_(std::move(exclude)),
      neighbours_(neighbours),
      cutOf_(std::move(cutOf)) {}

std::set<std::string> ClassFilter::boxes(const model::Model& model) const {
  // each pattern read once (DS-385), then asked of what it may take, found through the indexes (DS-931)
  std::set<std::string> selected;
  for (const auto& text : include_) {
    const Pattern pattern(model, text);
    for (const model::Entity* e : pattern.candidates(model))
      if (ClassBoxes::drawable(*e) && !e->expected && pattern.takes(*e)) selected.insert(e->id);
  }
  for (const auto& text : exclude_) {
    const Pattern pattern(model, text);
    for (auto it = selected.begin(); it != selected.end();) {
      it = pattern.takes(*model.find(*it)) ? selected.erase(it) : std::next(it);
    }
  }
  // neighbours: n widens the selection to what the selected entities relate to, n steps away. A step that adds
  // nothing ends the walk, since every step after it would add nothing either: an n past what the selection
  // reaches costs what the reach costs (DS-362)
  for (int step = 0; step < neighbours_; ++step) {
    std::set<std::string> grown = selected;
    for (const auto& r : model.index().all()) {
      if (!ClassBoxes::drawnAsEdge(r.kind)) continue;
      const model::Entity* from = model.find(r.from);
      const model::Entity* to = model.find(r.to);
      if (!from || !to) continue;
      const std::string fromClass = ClassBoxes::drawnFrom(model, *from);
      const model::Entity* fromEntity = model.find(fromClass);
      if (!fromEntity || !ClassBoxes::isBox(*fromEntity) || !ClassBoxes::isBox(*to) || to->expected || fromEntity->expected) continue;
      if (selected.count(fromClass)) grown.insert(r.to);
      if (selected.count(r.to)) grown.insert(fromClass);
    }
    if (grown.size() == selected.size()) break;  // grown holds selected: the same size is the same set
    selected = std::move(grown);
  }
  return selected;
}

std::set<std::string> ClassFilter::select(const model::Model& model) const {
  const std::set<std::string> taken = boxes(model);
  const std::set<std::string> around = ClassBoxes::containers(model, taken);
  std::set<std::string> out = taken;
  for (const auto& c : around) out.insert(c);
  const model::Entity* diagram = cutOf_.empty() ? nullptr : model.find(cutOf_);
  if (!diagram) return out;
  const axis::Cut cut(model, metamodel_, *diagram);
  if (!cut.written()) return out;
  std::set<std::string> shown;
  for (const auto& id : out)
    if (cut.standsFor(id) == id) shown.insert(id);  // what a closed box holds, the box stands for
  return shown;
}

// ---- sequence diagrams -----------------------------------------------------------------------

SequenceFilter::SequenceFilter(const model::Metamodel& metamodel, std::vector<std::string> include, int depth, std::string cutOf)
    : metamodel_(metamodel), include_(std::move(include)), depth_(depth), cutOf_(std::move(cutOf)) {}

int SequenceFilter::levelsOf(const model::Entity& diagram) {
  if (diagram.field("depth") == "*") return 1000;
  int levels = 0;
  return diagram.number("depth", levels) ? levels : 0;
}

std::string SequenceFilter::startOf(const std::string& pattern) {
  // a behaviour's identity starts with its subject's: `Class::op`, `Class::op / scenario` and `Class::op*` all name
  // identities under the part before the scenario or the *, whichever is shorter
  std::string start = pattern;
  const auto slash = pattern.find(" / ");
  if (slash != std::string::npos) start = pattern.substr(0, slash);
  if (!pattern.empty() && pattern.back() == '*' && pattern.size() - 1 < start.size()) start = pattern.substr(0, pattern.size() - 1);
  return start;
}

std::vector<Behaviour> SequenceFilter::behaviours(const model::Model& model) const {
  const model::Paths paths(model);
  std::vector<Behaviour> out;
  const std::map<std::string, model::Entity>& entities = model.entities();
  for (const auto& pattern : include_) {
    // every behaviour a pattern names is written under one identity, its subject's, so only the identities that start
    // with it are read, in their order, and not the whole model for each pattern (DS-939)
    const std::string from = startOf(pattern);
    for (auto it = entities.lower_bound(from); it != entities.end() && it->first.compare(0, from.size(), from) == 0; ++it) {
      const model::Entity& e = it->second;
      if (e.kind != model::Kind::Sequence || e.expected) continue;
      const std::string subjectId = model::Identity(e.id).subject().text();
      const bool prefix = !pattern.empty() && pattern.back() == '*' && e.id.rfind(pattern.substr(0, pattern.size() - 1), 0) == 0;
      // as it is written: `Class::op` the default, `Class::op / scenario` that one, `Class::op*` them all
      const bool isDefault = e.fields.find("scenario") == e.fields.end();
      const bool named = !isDefault && pattern == subjectId + " / " + e.fields.at("scenario");
      if (pattern == e.id || (pattern == subjectId && isDefault) || named || prefix) out.push_back({&e, kEveryBranch});
      // `Class::op / scenario` with no behaviour of its own: a named branch of the default one
      const auto slash = pattern.find(" / ");
      if (isDefault && slash != std::string::npos && pattern.substr(0, slash) == subjectId &&
          !model.find(model::Identity(subjectId).sequence(pattern.substr(slash + 3)).text()) &&
          paths.hasScenario(e.id, pattern.substr(slash + 3))) {
        out.push_back({&e, pattern.substr(slash + 3)});
      }
    }
  }
  return out;
}

std::set<std::string> SequenceFilter::select(const model::Model& model) const {
  std::set<std::string> out;
  // on a cut each participant is the box that stands for it, and the calls followed are the ones it says (DS-231)
  const model::Entity* diagram = cutOf_.empty() ? nullptr : model.find(cutOf_);
  const std::unique_ptr<axis::Cut> cut(diagram ? new axis::Cut(model, metamodel_, *diagram) : nullptr);
  auto on = [&cut](const std::string& id) { return cut ? cut->standsFor(id) : id; };
  for (const Behaviour& b : behaviours(model)) {
    const model::Entity* subject = model.find(model::Identity(b.sequence->id).subject().text());
    const bool function = subject && subject->kind == model::Kind::Function;
    const bool method = subject && (subject->kind == model::Kind::Method || subject->kind == model::Kind::Operation || function);
    const model::Entity* cls = method ? model.find(subject->scope) : subject;
    // a scenario of a use case starts from whoever asks, who is no part of the design (DS-232)
    if (cls && cls->kind != model::Kind::UseCase) out.insert(on(cls->id));
    for (const Walked& w : Walker(model).walk(b.sequence->id, b.path, depth_, cut.get())) {  // what it calls takes part (DS-130)
      const model::Entity* m = model.find(w.message);
      if (m->field("return") == "true") continue;
      for (const char* end : {"type", "from-type"}) {  // who receives, and who sends when it is written
        const std::string typeId = m->field(end);
        if (!typeId.empty() && model.find(typeId)) out.insert(on(typeId));
      }
    }
  }
  std::set<std::string> known;
  for (const auto& id : out)
    if (model.find(id)) known.insert(id);
  return known;
}

// ---- state diagrams --------------------------------------------------------------------------

StateFilter::StateFilter(std::vector<std::string> include) : include_(std::move(include)) {}

std::vector<std::string> StateFilter::machines(const model::Model& model) const {
  std::vector<std::string> out;
  for (const auto& pattern : include_) {
    const model::Entity* state = model.find(model::Identity(pattern).state().text());
    if (!state) state = model.find(pattern);
    if (state && state->kind == model::Kind::State) out.push_back(state->id);
  }
  return out;
}

std::set<std::string> StateFilter::select(const model::Model& model) const {
  std::set<std::string> out;
  for (const auto& machine : machines(model)) {
    out.insert(machine);
    for (const auto& pair : model.entities())  // the states the design describes
      if (pair.second.scope == machine) out.insert(pair.first);
  }
  return out;
}

// ---- requirements diagrams -------------------------------------------------------------------

RequirementsFilter::RequirementsFilter(const model::Metamodel& metamodel, std::vector<std::string> include, bool design, bool verifications,
                                       std::string cutOf)
    : metamodel_(metamodel), include_(std::move(include)), design_(design), verifications_(verifications), cutOf_(std::move(cutOf)) {}

std::set<std::string> RequirementsFilter::select(const model::Model& model) const {
  // the roots: artefacts named, or every artefact of a package / module
  std::set<std::string> roots;
  for (const auto& text : include_) {
    const Pattern pattern(model, text);  // the same reading as a class diagram's (DS-212), read once (DS-385)
    for (const auto& pair : model.entities()) {
      const model::Entity& e = pair.second;
      // what an artefact is, the metamodel says once: a use case is one too, so a diagram rooted on it draws it (DS-622)
      if (!metamodel_.isArtefact(e.kind) || e.expected) continue;
      if (pattern.takes(e)) roots.insert(e.id);
    }
  }
  // on a cut, what answers to a requirement is the box that stands for it (DS-231)
  const model::Entity* diagram = cutOf_.empty() ? nullptr : model.find(cutOf_);
  const std::unique_ptr<axis::Cut> cut(diagram ? new axis::Cut(model, metamodel_, *diagram) : nullptr);
  // the umbrella: what refines a root (down, transitively), what verifies it, what realises it. One walk from the roots
  // over what reaches each selected entity, never a pass over every relation of the model (DS-930)
  std::vector<std::string> kinds{"refines"};
  if (verifications_) kinds.push_back("verifies");
  if (design_) {
    kinds.push_back("satisfies");
    kinds.push_back("constrained-by");
  }
  std::set<std::string> selected = roots;
  std::deque<std::string> next(roots.begin(), roots.end());
  while (!next.empty()) {
    const std::string to = next.front();
    next.pop_front();
    for (const auto& kind : kinds) {
      for (const auto& r : model.index().toOfKind(to, kind)) {
        if (selected.count(r.from)) continue;
        const model::Entity* from = model.find(r.from);
        if (!from || from->expected) continue;
        // whatever answers to a requirement is drawn under it: a box, an interface, a function, a rule; a member or
        // an operation is lifted to the class or the interface that holds it (DS-220)
        if (from->kind == model::Kind::Method || from->kind == model::Kind::Attribute || from->kind == model::Kind::Operator ||
            from->kind == model::Kind::Operation)
          from = model.find(from->scope);
        if (from && cut && !metamodel_.isArtefact(from->kind)) from = model.find(cut->standsFor(from->id));
        if (!from || from->expected || selected.count(from->id)) continue;
        selected.insert(from->id);
        next.push_back(from->id);
      }
    }
  }
  return selected;
}

// ---- calls diagrams (DS-674) ------------------------------------------------------------------

CallsFilter::CallsFilter(std::vector<std::string> include) : include_(std::move(include)) {}

std::set<std::string> CallsFilter::callers(const model::Model& model) const {
  std::set<std::string> taken;
  for (const auto& text : include_) {
    const Pattern pattern(model, text);
    for (const auto& pair : model.entities())
      if (pair.second.kind == model::Kind::Function && !pair.second.expected && pattern.takes(pair.second)) taken.insert(pair.first);
  }
  return taken;
}

std::set<std::string> CallsFilter::boxes(const model::Model& model) const {
  std::set<std::string> out = callers(model);
  const Calls& calls = Calls::over(model);
  for (const auto& caller : callers(model)) {
    for (const Call& call : calls.of(caller)) {
      const std::string box = calls.boxOf(call);
      const model::Entity* e = model.find(box);
      if (e && !e->expected && ClassBoxes::isBox(*e)) out.insert(box);
      for (const Handed& handed : call.handed) out.insert(handed.function);  // passed as an argument: used (DS-691)
    }
  }
  return out;
}

std::set<std::string> CallsFilter::select(const model::Model& model) const {
  std::set<std::string> out = boxes(model);
  for (const auto& c : ClassBoxes::containers(model, out)) out.insert(c);
  return out;
}

// ---- call trees (DS-675) ------------------------------------------------------------------------

CallTreeFilter::CallTreeFilter(std::vector<std::string> include, int levels) : include_(std::move(include)), levels_(levels) {}

std::vector<std::string> CallTreeFilter::roots(const model::Model& model) const {
  std::vector<std::string> out;
  for (const auto& text : include_) {
    const Pattern pattern(model, text);
    for (const auto& pair : model.entities()) {
      const model::Kind k = pair.second.kind;
      if ((k == model::Kind::Function || k == model::Kind::Method) && !pair.second.expected && pattern.takes(pair.second) &&
          std::find(out.begin(), out.end(), pair.first) == out.end())
        out.push_back(pair.first);
    }
  }
  return out;
}

std::set<std::string> CallTreeFilter::select(const model::Model& model) const {
  std::set<std::string> out;
  const CallTree tree(model);
  std::vector<CallNode> open;
  for (const auto& root : roots(model)) open.push_back(tree.of(root, levels_));
  while (!open.empty()) {
    const CallNode node = open.back();
    open.pop_back();
    if (!node.callee.empty()) out.insert(node.callee);
    for (const auto& child : node.children) open.push_back(child);
  }
  return out;
}

// ---- callers diagrams (DS-677) ---------------------------------------------------------------

CallersFilter::CallersFilter(std::vector<std::string> include) : include_(std::move(include)) {}

std::vector<std::string> CallersFilter::targets(const model::Model& model) const {
  std::vector<std::string> out;
  for (const auto& text : include_) {
    const Pattern pattern(model, text);
    for (const auto& pair : model.entities()) {
      const model::Kind k = pair.second.kind;
      if ((k == model::Kind::Function || k == model::Kind::Method || k == model::Kind::Operation) && !pair.second.expected &&
          pattern.takes(pair.second) && std::find(out.begin(), out.end(), pair.first) == out.end())
        out.push_back(pair.first);
    }
  }
  return out;
}

std::set<std::string> CallersFilter::select(const model::Model& model) const {
  const Callers& callers = Callers::over(model);
  std::set<std::string> out;
  std::vector<std::string> open = targets(model);
  while (!open.empty()) {
    const std::string at = open.back();
    open.pop_back();
    if (!out.insert(at).second) continue;
    for (const CallSite& site : callers.of(at)) open.push_back(site.caller);
  }
  return out;
}

// ---- the filter of each kind of diagram ------------------------------------------------------

int FilterFactory::number(const model::Entity& diagram, const std::string& key, int every) {
  if (diagram.field(key) == "*") return every;
  int read = 0;
  return diagram.number(key, read) ? read : 0;
}

// the one place that names each filter: what a diagram takes is asked of it, by the kind the diagram writes
std::unique_ptr<IFilter> FilterFactory::of(const model::Metamodel& metamodel, const model::Entity& diagram) {
  if (diagram.kind != model::Kind::Diagram) return nullptr;
  const std::string kind = diagram.field("kind");
  const std::vector<std::string> include = splitTrimmed(diagram.field("include"), ',');
  if (kind == "sequence" || kind == "tour")
    return std::unique_ptr<IFilter>(new SequenceFilter(metamodel, include, number(diagram, "depth", 1000), diagram.id));
  if (kind == "state" || kind == "table") return std::unique_ptr<IFilter>(new StateFilter(include));  // both are of a machine
  if (kind == "calls") return std::unique_ptr<IFilter>(new CallsFilter(include));
  if (kind == "callers") return std::unique_ptr<IFilter>(new CallersFilter(include));
  if (kind == "calltree")
    return std::unique_ptr<IFilter>(new CallTreeFilter(include, diagram.field("depth").empty() ? 1 : number(diagram, "depth", 1000)));
  if (kind == "requirement") {
    const std::vector<std::string> shown = splitTrimmed(diagram.field("show"), ',');
    const std::set<std::string> show(shown.begin(), shown.end());
    return std::unique_ptr<IFilter>(new RequirementsFilter(metamodel, include, show.empty() || show.count("design"),
                                                           show.empty() || show.count("verifications"), diagram.id));
  }
  return std::unique_ptr<IFilter>(
      new ClassFilter(metamodel, include, splitTrimmed(diagram.field("exclude"), ','), number(diagram, "neighbours", 0), diagram.id));
}

}  // namespace query
}  // namespace ds
}  // namespace drift
