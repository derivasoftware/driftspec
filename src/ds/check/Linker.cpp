#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <vector>

#include "Shared.hpp"
#include "drift/ds/check/Evaluator.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/Spelling.hpp"

namespace drift {
namespace ds {
namespace check {

std::string Linker::name() const { return "linker"; }

std::vector<std::string> Linker::needs() const { return {}; }

Linker::Linker(Context& context)
    : context_(&context), model_(&context.model()), metamodel_(&context.metamodel()), resolver_(&context.resolver()) {}

std::vector<drift::core::finding::Finding> Linker::run() {
  defineLoneExtensions();
  // a name read out of a type, a base or a bound relates only to what the design declares; any other name is
  // text, with no expected node and no finding: allow incompleteness, say incoherence (DS-18)
  // what a behaviour is of that nothing declares waits for the end: by then every other reference has declared what it
  // expects, so a story's requirement cited by an @requirement is that requirement, whichever file is read first, and
  // not a class its story expects; one that resolves keeps its place (DDEV-1707)
  std::vector<const bind::Reference*> every, waiting, captures;
  for (const auto& r : context_->notes().references) (r.relation == "contains" ? captures : every).push_back(&r);
  // the captures first (@contains, DS-950): a path written through one resolves once it is known, whatever the order read
  linkCaptures(captures);
  for (const bool last : {false, true})
    for (const bind::Reference* at : last ? waiting : every) {
      const bind::Reference& r = *at;
      // resolved once: until resolveReference declares an expected node, nothing here changes what a name resolves to,
      // and a reference was resolved three times (DS-686)
      const model::NameForm form = model::NameForm::of(r.target);  // read once for every question below (DS-734)
      std::string resolved = resolver_->resolve(r.target, r.scope, form);
      if (r.reversed) {  // @class X::Box for Box<1>
        const std::string written = templateNamed(resolved.empty() ? r.target : resolved);
        if (!written.empty()) resolved = written;
      }
      // a name in a spec that was not read relates nothing and is said nowhere (REQ-00908-1)
      if (resolved.empty() && model_->specs().namesUnread(r.target)) continue;
      if (!last && resolved.empty() && r.relation == "behaviour-of") {
        waiting.push_back(&r);
        continue;
      }
      if (reportAmbiguous(r, resolved, form)) continue;
      if (r.soft) {
        const model::Entity* e = resolved.empty() ? nullptr : model_->find(resolved);
        if (!e || e->expected) continue;
      }
      resolveReference(r, resolved);
    }
  unifyBehaviours();
  for (const auto& r : context_->notes().references) checkTemplateBound(r);
  return context_->take();
}

void Linker::linkCaptures(const std::vector<const bind::Reference*>& captures) {
  std::set<std::pair<std::string, std::string>> holding;  // (deployment, box): what each one holds, nested or captured
  std::set<std::string> nestsRead;                        // the deployments whose nesting is in `holding`
  for (const bind::Reference* at : captures) {
    const bind::Reference& r = *at;
    const model::Entity* container = model_->find(r.from);
    if (container && container->kind != model::Kind::Deployment) {
      // only a deployment captures in this slice (DS-950 Q5; a package's captures are DS-894 slice 5): said with the
      // code a relation between kinds the language does not join takes, and related to nothing
      context_->report(context_->metamodel().finding(model::Code::E_RELATION_KIND,
                                                     r.from + " is a " + metamodel_->nameOf(container->kind) +
                                                         ": only a deployment holds with @contains what is declared elsewhere; nest " +
                                                         r.target + " in it, or capture it in a deployment",
                                                     r.location, r.from));
      continue;
    }
    if (nestsRead.insert(r.from).second)  // what it nests, held before any capture
      for (const model::Relation& n : model_->index().relationsFromOfKind(r.from, "contains")) holding.insert({r.from, n.to});
    // core@memory::* : the modules and deployments its box nests, its direct children only (DS-950 Q2)
    const bool pattern = r.target.size() > 3 && r.target.compare(r.target.size() - 3, 3, "::*") == 0;
    const std::string written = pattern ? r.target.substr(0, r.target.size() - 3) : r.target;
    const model::NameForm form = model::NameForm::of(written);
    // a box written whole is that box (a package's path names no class to resolve); else the name as references resolve
    const std::string resolved = model_->find(written) ? written : resolver_->resolve(written, r.scope, form);
    if (resolved.empty() && model_->specs().namesUnread(written)) continue;  // in a spec not read: it says nothing (REQ-00908-1)
    if (!pattern && reportAmbiguous(r, resolved, form)) continue;
    const model::Entity* box = resolved.empty() ? nullptr : model_->find(resolved);
    if (!box || box->expected) {
      context_->report(context_->metamodel().finding(
          model::Code::E_CAPTURE_UNKNOWN, written + ", which " + r.from + " holds with @contains, is declared nowhere in the workspace",
          r.location, r.from));
      continue;
    }
    if (!pattern) {
      capture(r, box->id, holding);
      continue;
    }
    std::vector<std::string> children;
    for (const model::Relation& n : model_->index().relationsFromOfKind(box->id, "contains")) {
      const model::Entity* child = n.capture ? nullptr : model_->find(n.to);
      if (child && !child->expected && (child->kind == model::Kind::Module || child->kind == model::Kind::Deployment))
        children.push_back(child->id);
    }
    if (children.empty()) {
      context_->report(context_->metamodel().finding(model::Code::E_CAPTURE_UNKNOWN,
                                                     r.target + ", which " + r.from + " holds with @contains, matches nothing: " + box->id +
                                                         " nests no module or deployment",
                                                     r.location, r.from),
                       {box->id});  // the box it reads: a module nested in it explains it
      continue;
    }
    for (const std::string& child : children) capture(r, child, holding);
  }
  reportCaptureCycles();
}

void Linker::capture(const bind::Reference& reference, const std::string& held, std::set<std::pair<std::string, std::string>>& holding) {
  if (!kindAllowed(reference, held)) return;
  if (!holding.insert({reference.from, held}).second) {
    context_->report(context_->metamodel().finding(
                         model::Code::W_CAPTURE_REPEATED,
                         reference.from + " already holds " + held + ": it is held once, " + reference.target + " adds nothing",
                         reference.location, reference.from),
                     {held});
    return;
  }
  model::Relation made{"contains", reference.from, held, reference.location, reference.multiplicity};
  made.capture = true;  // only @contains refers by contains: nesting relates in the binder (DS-950)
  model_->relate(std::move(made));
}

void Linker::reportCaptureCycles() {
  // the deployments, and the deployments each holds; a set that holds each other is said once, from its first name
  std::map<std::string, std::vector<const model::Relation*>> holds;
  const model::Index index = model_->index();
  bool captured = false;
  index.visitAll([&](const model::Relation& r) {
    if (r.kind != "contains") return;
    const model::Entity* from = model_->find(r.from);
    const model::Entity* to = model_->find(r.to);
    if (!from || !to || from->kind != model::Kind::Deployment || to->kind != model::Kind::Deployment) return;
    holds[r.from].push_back(&r);
    captured = captured || r.capture;
  });
  if (!captured) return;  // nesting alone is a tree
  std::set<std::string> said;
  for (const auto& start : holds) {
    if (said.count(start.first)) continue;
    // the way back to `start`, if any: depth first, each deployment once
    std::vector<const model::Relation*> way;
    std::set<std::string> seen;
    const std::function<bool(const std::string&)> back = [&](const std::string& at) -> bool {
      const auto out = holds.find(at);
      if (out == holds.end()) return false;
      for (const model::Relation* r : out->second) {
        way.push_back(r);
        if (r->to == start.first) return true;
        if (seen.insert(r->to).second && back(r->to)) return true;
        way.pop_back();
      }
      return false;
    };
    if (!back(start.first)) continue;
    std::string chain = start.first;
    const model::Relation* closing = way.front();
    std::vector<std::string> held;  // every deployment of the cycle: a change to one explains it
    for (const model::Relation* r : way) {
      chain += " holds " + r->to;
      held.push_back(r->to);
      said.insert(r->to);
      if (r->capture) closing = r;  // said where a capture closes it: nesting alone never does
    }
    context_->report(context_->metamodel().finding(model::Code::E_CONTAINS_CYCLE, chain + ": a deployment cannot hold what holds it",
                                                   closing->location, closing->from),
                     held);
  }
}

// a bare name two classes of its package share relates nothing, and is said once for each place it is
// written: an incoherence, not an incompleteness (DS-325)
bool Linker::reportAmbiguous(const bind::Reference& reference, const std::string& resolved, const model::NameForm& form) {
  const std::vector<std::string> candidates = resolver_->ambiguous(reference.target, reference.scope, resolved, form);
  if (candidates.empty()) return false;
  const std::string written = reference.target.substr(0, reference.target.find('<'));
  const drift::core::finding::Location& at = reference.location;
  const std::string use = at.file + ":" + std::to_string(at.line) + ":" + std::to_string(at.column) + " " + reference.from + " " + written;
  if (!context_->reported().insert("ambiguous " + use).second) return true;
  std::string names;
  for (const auto& c : candidates) names += (names.empty() ? "" : ", ") + c;
  const bool overloads = candidates.front().back() == ')';  // operations of one name, not classes (DS-455)
  drift::core::finding::Finding finding = context_->metamodel().finding(
      model::Code::W_NAME_AMBIGUOUS,
      "'" + written + "' in " + reference.from + " names " + std::to_string(candidates.size()) +
          (overloads ? " operations of that name: " + names + "; it relates nothing until its parameter types are written"
           : form.absolute
               ? " entities, through captures of one name: " + names + "; it relates nothing until it is written from their homes"
               : " classes of its package: " + names + "; it relates nothing until it is qualified"),
      reference.location, reference.from);
  finding.bound = candidates;  // what it reads besides where it is written: a change to one explains it (DS-1068)
  context_->report(finding);
  return true;
}

void Linker::defineLoneExtensions() {
  // a class body with only its requirements reads as an extension; when no other block of the
  // workspace defines that class, it is the class, empty, and its scope contains it (DS-20)
  std::vector<model::Entity> lone;
  for (const auto& pair : model_->entities()) {
    const model::Entity& e = pair.second;
    if (e.expected && e.kind == model::Kind::Class && e.has("extension")) lone.push_back(e);
  }
  for (model::Entity e : lone) {
    e.expected = false;
    e.flags.erase(std::remove(e.flags.begin(), e.flags.end(), "extension"), e.flags.end());
    model_->declare(e);
    if (model_->find(e.scope)) model_->relate({"contains", e.scope, e.id, e.location, ""});
  }
}

// the declared name a reference nobody declares was most likely meant to be (DS-906): one of the kind it expects (a
// behaviour's subject may be a class, a method or a function), spelled the same in other capitals or one letter off
// (an artefact's id: two neighbours swapped, as another digit is another artefact), the nearest to where the
// reference stands; "" when none is
std::string Linker::nearestDeclared(const bind::Reference& reference, const model::Entity& expected) const {
  const auto lower = [](std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
  };
  // an artefact is compared by its id without revision, on both sides (the expected one keeps its revision, DS-985)
  const std::string wantedId =
      metamodel_->isArtefact(expected.kind) ? model::ArtefactName(expected.id).withoutRevision().text() : expected.id;
  const std::string wanted = lower(wantedId.substr(wantedId.rfind(':') == std::string::npos ? 0 : wantedId.rfind(':') + 1));
  if (wanted.size() < 3) return "";
  const bool subject = reference.relation == "behaviour-of";
  const model::Entity* best = nullptr;
  std::size_t shared = 0;
  for (const auto& pair : model_->entities()) {
    const model::Entity& e = pair.second;
    if (e.expected || e.id == expected.id) continue;
    const bool kind = subject ? e.kind == model::Kind::Class || e.kind == model::Kind::Method || e.kind == model::Kind::Function
                              : e.kind == expected.kind;
    if (!kind) continue;
    const std::string own = metamodel_->isArtefact(e.kind) ? model::ArtefactName(e.id).withoutRevision().text() : e.id;
    const std::string name = lower(own.substr(own.rfind(':') == std::string::npos ? 0 : own.rfind(':') + 1));
    // an artefact's id is digits, and another digit is another artefact: only two neighbours swapped is a slip
    const bool near =
        metamodel_->isArtefact(e.kind) ? model::Spelling::swapApart(name, wanted) : model::Spelling::oneEditApart(name, wanted);
    if (name != wanted && !near) continue;
    std::size_t common = 0;  // the characters its identity shares with where the reference stands, from the start
    while (common < e.id.size() && common < expected.id.size() && e.id[common] == expected.id[common]) ++common;
    if (best == nullptr || common > shared) {
      best = &e;
      shared = common;
    }
  }
  if (best == nullptr) return "";
  if (metamodel_->isArtefact(best->kind)) return best->id;
  // what a sequence is of: its path as the sequence's scope reaches it, which may differ from the path written
  // (Factory::Factory::credential written, Factory::credential declared: DS-1150)
  if (subject) {
    for (std::string at = reference.scope; !at.empty(); at = model::Identity(at).scope().text()) {
      const std::string prefix = at.back() == '@' ? at : at + "::";
      if (best->id.compare(0, prefix.size(), prefix) == 0) return best->id.substr(prefix.size());
    }
  }
  // written as the reference was: what it put before the name, then the name declared
  const std::size_t cut = reference.target.rfind(':');
  return (cut == std::string::npos ? "" : reference.target.substr(0, cut + 1)) + best->id.substr(best->id.rfind(':') + 1);
}

std::string Linker::templateNamed(const std::string& name) const {
  if (name.find('<') != std::string::npos || model_->find(name)) return "";
  const std::string start = name + "<";
  std::string found;
  for (auto it = model_->entities().lower_bound(start); it != model_->entities().end() && it->first.rfind(start, 0) == 0; ++it) {
    if (it->second.expected || it->first.find("::", start.size()) != std::string::npos) continue;  // a member is no template
    if (!found.empty()) return "";                                                                 // two arities: neither is meant
    found = it->first;
  }
  return found;
}

void Linker::resolveReference(const bind::Reference& reference, const std::string& resolved) {
  const bool artefactRef = metamodel_->isArtefact(reference.expectedKind);
  if (artefactRef && model::ArtefactName::matches(reference.target)) {
    if (!model::ArtefactName(reference.target).hasRevision()) {
      // a link goes against a revision: an unpinned one says nothing about which text was meant
      context_->report(context_->metamodel().finding(
          model::Code::E_REF_UNPINNED,
          reference.from + " refers to " + reference.target + " without a revision; write " + reference.target + "-<revision>",
          reference.location, reference.from));
      return;
    }
    // the declared revision of that artefact, whatever it is
    const std::string declaredId = model_->index().revisionOf(reference.target);
    if (!declaredId.empty() && declaredId != reference.target) {
      context_->report(context_->metamodel().finding(model::Code::W_REVISION_DRIFT,
                                                     reference.from + " refers to " + reference.target + " but the workspace declares " +
                                                         declaredId + ": the link is behind the artefact",
                                                     reference.location, reference.from),
                       {declaredId});  // the revision the workspace declares (DS-1121)
      model_->relate({reference.relation, reference.from, declaredId, reference.location, reference.multiplicity});
      return;
    }
  }
  std::string target = resolved;
  if (target.empty()) {
    // nobody declares it: an EXPECTED node, reported once (R6)
    model::Entity expected;
    // what a behaviour is of, named by an artefact's id, is a requirement: no class, method or function has a name of
    // that shape, and a story is told of a requirement, declared here or in argos (DDEV-1707)
    const bool story = reference.relation == "behaviour-of" && model::ArtefactName::matches(reference.target);
    expected.kind = story ? model::Kind::Requirement : reference.expectedKind;
    expected.name = reference.target;
    expected.scope = reference.scope;
    const bool artefact = metamodel_->isArtefact(expected.kind);
    const std::string pkg = model::Scope(reference.scope).package().text();  // the innermost package
    if (artefact) {
      // the artefact as the link names it, revision kept (an unpinned link stopped above): a requirement another
      // notation declares (argos's YAML, REQ-00068-2) is found by the id it is declared with (DS-985)
      expected.id = reference.target;
    } else if (model::Identity(reference.target).isAbsolute()) {
      expected.id = reference.target;  // absolute
    } else if (reference.target.find("::") != std::string::npos && reference.relation == "behaviour-of" && !story) {
      // what a sequence is of is read from the sequence's module, as its bare name is: a path nobody declares waits
      // there, not at the package root as a class of that path (Factory::Factory::credential in module forge waits at
      // p@forge::Factory::Factory::credential, DS-1150)
      expected.id = model::Scope(reference.scope).qualify(reference.target).text();
    } else if (reference.target.find("::") != std::string::npos) {
      expected.id = pkg + reference.target;  // module-qualified, in this package
    } else {
      expected.id = model::Scope(reference.scope).qualify(reference.target).text();  // bare, in this scope
    }
    expected.location = reference.location;
    expected.expected = true;
    model_->declare(expected);
    target = expected.id;
    // a use case nobody declares is said once, by the use case check (W-USECASE-UNDECLARED), as before its
    // links were resolved here (DS-116)
    if (reference.expectedKind != model::Kind::UseCase && context_->reported().insert(target).second) {
      const std::string name = model::Identity(reference.target).diagramName();
      // what a behaviour is of may be a class, a method or a function: not called a class when nothing has the name
      // (DS-859, LANG-06)
      const std::string message =
          reference.relation == "behaviour-of" && !story
              ? name + ", which " + reference.from +
                    " is the behaviour of, is declared nowhere in the workspace: no class, method or function has that name"
              : metamodel_->nameOf(expected.kind) + " " + (story ? reference.target : name) + " is referenced by " + reference.from +
                    " but declared nowhere in the workspace";
      const std::string near = nearestDeclared(reference, expected);
      context_->report(context_->metamodel().finding(model::Code::W_REF_UNDECLARED,
                                                     near.empty() ? message : message + ": did you mean " + near + "?", reference.location,
                                                     reference.from));
    }
  }
  if (reference.relation == "part-of") {  // a package reopened by its path: the outer package contains it, as nesting would say
    model_->relate({"contains", target, reference.from, reference.location, ""});
    return;
  }
  if (reference.reversed && !resolved.empty()) {  // @class X in a requirement: X must be a class (REQ-00960-1)
    const model::Entity* named = model_->find(target);
    if (named && !named->expected && named->kind != reference.expectedKind) {
      const std::string is = metamodel_->nameOf(named->kind);
      context_->report(
          context_->metamodel().finding(model::Code::E_RELATION_KIND,
                                        reference.from + " names " + target + " as a " + metamodel_->nameOf(reference.expectedKind) +
                                            ", and it is a " + is + ": write @" + is + " " + reference.target,
                                        reference.location, reference.from),
          {target});  // the entity of another kind it names (DS-1121)
      return;
    }
  }
  if (!kindAllowed(reference, target)) return;
  if (reference.reversed) {  // @class X in a requirement: the entity named is the relation's start (REQ-00960-1)
    model_->relate({reference.relation, target, reference.from, reference.location, reference.multiplicity});
    return;
  }
  model_->relate({reference.relation, reference.from, target, reference.location, reference.multiplicity});
  const std::string& r = reference.relation;
  if (r == "uses" || r == "owns" || r == "refs" || r == "shares" || r == "inherits" || r == "bounded-by") {
    context_->checkVisibility(reference.from, target, reference.location);
    context_->checkLeak(reference.from, target, reference.location);
  }
}

// A reference binds only into a relation the language declares between those two kinds (REQ-00066-2):
// a class that names an interface as its base does not inherit from it, it realises it, and is told so.
bool Linker::kindAllowed(const bind::Reference& reference, const std::string& target) {
  const model::RelationSpec* spec = metamodel_->relationOf(reference.relation);
  const std::string& start = reference.reversed ? target : reference.from;  // written at the other end (REQ-00960-1)
  const std::string& end = reference.reversed ? reference.from : target;
  const model::Entity* from = model_->find(start);
  const model::Entity* to = model_->find(end);
  if (!spec || !from || !to || to->expected || (reference.reversed && from->expected) || metamodel_->joins(*spec, from->kind, to->kind))
    return true;
  const std::string kind = metamodel_->nameOf(to->kind);
  // a usecase, said "you": the one kind whose vowel is not an's (DS-226)
  const std::string article = std::string("aeio").find(kind[0]) == std::string::npos ? ", a " : ", an ";
  std::string message = start + " " + reference.relation + " " + end + article + kind + ": the language joins " + reference.relation +
                        " only between other kinds";
  if (reference.relation == "owns" && to->kind == model::Kind::Interface)  // DS-224: owns is the default of an attribute
    message = reference.from + " owns the interface " + target + ": an attribute refers to an interface, write - refs " + from->name +
              ": " + to->name;
  else if (reference.relation == "inherits" && to->kind == model::Kind::Interface)
    message =
        reference.from + " names the interface " + target + " as its base: a class realises an interface, write @interface " + to->name;
  else
    for (const model::AnnotationSpec& a : metamodel_->annotations()) {  // the annotation that does join them (DS-859, LANG-06)
      // a known annotation, written with its @; not the row of any other word, which only refers
      if (a.name.size() < 2 || a.name[0] != '@' || a.name[1] == '<' || a.relation == "refers" || a.relation == reference.relation) continue;
      const model::RelationSpec* fits = metamodel_->relationOf(a.relation);
      if (fits && metamodel_->joins(*fits, from->kind, to->kind)) {
        message += "; write " + a.name + " " + reference.target.substr(0, reference.target.find('<'));
        break;
      }
    }
  context_->report(context_->metamodel().finding(model::Code::E_RELATION_KIND, message, reference.location, reference.from),
                   {target});  // the end that does not fit (DS-1121)
  return false;
}

// Repository<Relation> against class Repository<T: Entity> (R15)
void Linker::checkTemplateBound(const bind::Reference& reference) {
  if (reference.args.empty()) return;
  const std::string templateId = resolver_->resolve(reference.target, reference.scope);
  const model::Entity* tpl = templateId.empty() ? nullptr : model_->find(templateId);
  if (!tpl || tpl->expected) return;
  const std::vector<model::Param>& params = tpl->params;
  for (size_t i = 0; i < params.size() && i < reference.args.size(); ++i) {
    if (params[i].type.empty() || reference.args[i].empty()) continue;  // no bound, or the user's own parameter (DS-18)
    const std::string boundId = resolver_->resolve(params[i].type, tpl->scope);
    const std::string argId = resolver_->resolve(reference.args[i], reference.scope);
    const model::Entity* arg = argId.empty() ? nullptr : model_->find(argId);
    if (boundId.empty() || !arg || arg->expected) continue;  // waits for a declaration (R6)
    if (!resolver_->derives(argId, boundId)) {
      context_->report(context_->metamodel().finding(model::Code::E_TEMPLATE_BOUND,
                                                     reference.args[i] + " does not satisfy " + params[i].name + ": " + params[i].type +
                                                         " of " + templateId + " (used by " + reference.from + ")",
                                                     reference.location, reference.from),
                       {templateId, argId, boundId});  // the template, the argument and the bound it does not meet (DS-1121)
    }
  }
}

// `sequence ds@ds::Checker::run / timeout` written in another module is the same behaviour
// as one written beside the class: its identity is the subject it resolves to (B1, B2)
void Linker::unifyBehaviours() {
  std::vector<std::pair<std::string, std::string>> moves;  // old id, new id
  for (const auto& r : model_->index().relationsOfKind("behaviour-of")) {
    const model::Entity* seq = model_->find(r.from);
    const model::Entity* subject = model_->find(r.to);
    if (!seq || !subject || subject->expected) continue;
    if (seq->kind != model::Kind::Sequence && seq->kind != model::Kind::State) continue;
    const auto scenario = seq->fields.find("scenario");
    const std::string wanted = seq->kind == model::Kind::State
                                   ? model::Identity(subject->id).state().text()
                                   : model::Identity(subject->id).sequence(scenario == seq->fields.end() ? "" : scenario->second).text();
    if (wanted != seq->id) moves.push_back({seq->id, wanted});
  }
  for (const auto& m : moves) {
    if (model_->rename(m.first, m.second)) context_->renamed()[m.first] = m.second;
  }
}

}  // namespace check
}  // namespace ds
}  // namespace drift
