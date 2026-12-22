#include "drift/ds/model/Metamodel.hpp"

#include <algorithm>
#include <stdexcept>

// The metamodel's kinds and relations, built once when it is made (DS-341); its catalogue of codes is in
// Codes.cpp and how each kind is written in WrittenForms.cpp.

namespace drift {
namespace ds {
namespace model {

Metamodel::Metamodel()
    : names_(buildNames()),
      forms_(writtenForms()),
      kinds_(describe(build())),
      identityFields_(buildIdentityFields()),
      relations_(buildRelations()),
      catalogue_(buildCodes(), drift::core::finding::SeverityTable(buildSeverities())),
      known_(buildKnownAnnotations()),
      other_(buildOtherAnnotation()),
      annotations_(buildAnnotations()) {}

bool Metamodel::reservedField(const std::string& name) { return name == "name" || name == "id"; }

FieldSpec Metamodel::spec(const std::string& name, FieldType type, FieldSource source, const std::string& meaning) {
  // what a rule reads as name(x) and id(x) is the entity's own: no kind declares a field that would shadow it (DS-403)
  if (reservedField(name)) throw std::logic_error("'" + name + "' is reserved: no kind declares a field of that name");
  return {name, type, source, meaning};
}
FieldSpec Metamodel::writtenField(const std::string& name, FieldType type, const std::string& meaning) {
  return spec(name, type, FieldSource::Written, meaning);
}
FieldSpec Metamodel::syntax(const std::string& name, FieldType type, const std::string& meaning) {
  return spec(name, type, FieldSource::Syntax, meaning);
}
FieldSpec Metamodel::derived(const std::string& name, FieldType type, const std::string& meaning) {
  return spec(name, type, FieldSource::Derived, meaning);
}
// a field written with one of a closed set of values: any other is W-FIELD-VALUE (DS-211)
FieldSpec Metamodel::closed(const std::string& name, FieldType type, const std::string& meaning, std::vector<std::string> values) {
  return {name, type, FieldSource::Written, meaning, std::move(values)};
}

FieldSpec Metamodel::holdingIdentity(FieldSpec field) {
  field.identity = true;
  return field;
}

std::vector<std::string> Metamodel::buildIdentityFields() const {
  std::vector<std::string> out;
  for (const auto& k : kinds_)
    for (const auto& f : k.fields)
      if (f.identity && std::find(out.begin(), out.end(), f.name) == out.end()) out.push_back(f.name);
  return out;
}

std::vector<FieldSpec> Metamodel::plus(std::vector<FieldSpec> base, const std::vector<FieldSpec>& more) {
  base.insert(base.end(), more.begin(), more.end());
  return base;
}

std::vector<KindSpec> Metamodel::describe(std::vector<KindSpec> kinds) const {  // how each is written (WrittenForms.cpp)
  for (auto& k : kinds) {
    k.syntax = syntaxOf(k.kind);
    k.example = exampleOf(k.kind);
    k.category = categoryOf(k.kind);
    k.ordered = keepsOrder(k.kind);
  }
  return kinds;
}

// the Owner's table (DS-427, 2026-11-25): structure, artefact, behaviour, logic (as the manual's perspectives have it)
// and view
Category Metamodel::categoryOf(Kind kind) {
  switch (kind) {
    case Kind::Requirement:
    case Kind::Verification:
    case Kind::Constraint:
    case Kind::UseCase:
    case Kind::Outcome:
      return Category::Artefact;
    case Kind::Sequence:
    case Kind::Message:
    case Kind::Frame:
    case Kind::View:
      return Category::Behaviour;
    case Kind::Rule:
    case Kind::Definition:
    case Kind::State:
      return Category::Logic;
    case Kind::Diagram:
    case Kind::Step:  // a step of a walkthrough, which is a diagram: what shows the design (DS-468)
      return Category::View;
    default:  // package, module, interface, operation, class, enum, function, method, attribute, operator
      return Category::Structure;
  }
}

bool Metamodel::keepsOrder(Kind kind) {
  // m0, f0 and 1, 2...: a place, not a name; a frame's messages and frames too, as a sequence's (DS-1058)
  return kind == Kind::Sequence || kind == Kind::Frame || kind == Kind::Diagram;
}

std::string Metamodel::categoryName(Category category) {
  switch (category) {
    case Category::Artefact:
      return "artefact";
    case Category::Behaviour:
      return "behaviour";
    case Category::Logic:
      return "logic";
    case Category::View:
      return "view";
    default:
      return "structure";
  }
}

std::vector<KindSpec> Metamodel::build() {
  // the fields several kinds carry the same
  const FieldSpec kVisibility = syntax("visibility", FieldType::Name, "- when private to its parent, + otherwise");
  const FieldSpec kParams = syntax("params", FieldType::Params, "the parameters, name: type");
  const FieldSpec kReturns = syntax("returns", FieldType::Type, "what it gives back");
  // what a rule reads with has(m.types, "dict"): each name the code writes in the types, declared or not (DS-1142)
  const FieldSpec kTypes =
      derived("types", FieldType::Names, "every type name its parameters and what it gives back name, declared or not, once each");
  const FieldSpec kNote = writtenField("note", FieldType::Text, "a remark kept with the declaration");
  const FieldSpec kFails = syntax("fails", FieldType::Names, "what it promises it may fail with: fails A, B; fails nothing promises none");
  const FieldSpec kEscapes =
      derived("escapes", FieldType::Names, "the failures that escape it, from where they start and where they are handled");
  const FieldSpec kEscapePath = derived("escape.*", FieldType::Text,
                                        "how a failure escapes it: the operations it comes up through, and the behaviour that starts it");
  const FieldSpec kLanguage = writtenField("language", FieldType::Name,
                                           "what its code is written in: any language, one lowercase word (cpp, c, python, go, erlang); "
                                           "held by what it holds unless that says otherwise");
  const Kind P = Kind::Package, M = Kind::Module, Cl = Kind::Class;
  std::vector<KindSpec> k;
  k.push_back({P,
               "a box of the system: organisation above the code; packages nest and reopen",
               {writtenField("title", FieldType::Text, "what the package is"), writtenField("owner", FieldType::Name, "who answers for it"),
                kLanguage},
               {},
               {P},
               true});
  // a deployment nests modules as a package does, and they are its own; one it captures with @contains is not (DS-950)
  k.push_back(
      {M, "a namespace of the code inside a package; modules nest and reopen", {kVisibility, kLanguage}, {}, {P, M, Kind::Deployment}});
  // what is built and shipped (DS-894 D1, DS-950): one keyword, its kind one of three (DS-950 Q4), which it draws; a
  // version only when written, which the release tooling may write and argos compares with the build, never ds
  k.push_back(
      {Kind::Deployment,
       "what is built and shipped: a library, an executable or a bundle; it nests modules and deployments, and holds one "
       "declared elsewhere with @contains",
       {closed("kind", FieldType::Name,
               "library (linked into another deployment), executable (run as a process) or bundle (shipped as one "
               "thing that holds other deployments)",
               {"library", "executable", "bundle"}),
        writtenField("version", FieldType::Name, "its version, when written"), writtenField("title", FieldType::Text, "what it is")},
       {},
       {P, Kind::Deployment}});
  appendArtefacts(k);  // requirement, verification, constraint, use case, outcome: generated from the driftspec domain (DS-965)
  k.push_back(
      {Kind::Interface,
       "an external interface of a process or a library",
       {closed("kind", FieldType::Name, "what the interface is to who uses it", {"cli", "gui", "http", "library", "lsp", "mcp"}),
        writtenField("transport", FieldType::Name, "how it travels"), writtenField("encoding", FieldType::Text, "how it is serialised")},
       {},
       {P, M}});
  k.push_back(
      {Kind::Operation,
       "an operation an interface offers",
       {kParams, kReturns, kTypes, kFails, kEscapes, kEscapePath, writtenField("command", FieldType::Text, "how it is invoked"),
        writtenField("stdout", FieldType::Text, "what it writes out"), writtenField("stderr", FieldType::Text, "what it writes as errors"),
        writtenField("exit *", FieldType::Name, "the scenario each exit code stands for")},
       {},
       {Kind::Interface}});
  k.push_back(
      {Kind::View, "a state of an interface's navigation", {writtenField("text", FieldType::Text, "what it shows")}, {}, {Kind::State}});
  k.push_back(
      {Cl,
       "a class or a dataclass",
       {kVisibility, kNote,
        derived("stereotypes", FieldType::Names,
                "what the check reads from the declaration: interface, abstract, value, equatable, ordered, hashable, printable"),
        syntax("params", FieldType::Params, "the template parameters"), syntax("operators", FieldType::Names, "the operators it declares"),
        syntax("bound.*", FieldType::Type, "the bound of a template parameter"),
        syntax("bases", FieldType::Text, "its bases as written, template arguments and all")},
       {"dataclass", "extension"},  // abstract is derived into stereotypes, never a flag
       {M}});
  k.push_back({Kind::Enum, "a closed set of values", {kVisibility, syntax("values", FieldType::Names, "its values")}, {}, {M}});
  k.push_back({Kind::Function,
               "a free function of a module",
               {kParams, kReturns, kTypes, kVisibility, kNote, kFails, kEscapes, kEscapePath,
                syntax("template", FieldType::Names, "its own template parameters")},
               {},
               {M}});
  k.push_back({Kind::Method,
               "an operation of a class",
               {kParams, kReturns, kTypes, kVisibility, kNote, kFails, kEscapes, kEscapePath,
                syntax("template", FieldType::Names, "its own template parameters")},
               {"abstract", "static", "const", "constructor", "destructor"},
               {Cl}});
  k.push_back({Kind::Attribute,
               "a field of a class, or a variable of a module (DS-26)",
               {syntax("type", FieldType::Type, "its type"),
                derived("types", FieldType::Names, "every type name its type names, declared or not, once each"), kVisibility,
                syntax("default", FieldType::Text, "its initial value")},
               {"owns", "refs", "shares", "many", "optional"},
               {Cl, M}});
  k.push_back(
      {Kind::Operator, "an operator of a class", {syntax("symbol", FieldType::Name, "the operator"), kParams, kReturns, kTypes}, {}, {Cl}});
  k.push_back(
      {Kind::Sequence,
       "the behaviour of a class, a method, a function, an interface, an operation, a package, a module, a use case "
       "or the requirement whose story it tells, as messages in order",
       {syntax("subject", FieldType::Name, "whose behaviour it is"),
        syntax("scenario", FieldType::Name, "the scenario, when written apart"), syntax("local.*", FieldType::Type, "a local and its type"),
        derived("types", FieldType::Names, "every type name its locals and participants name, declared or not, once each")},
       {},
       {P, M}});
  k.push_back({Kind::Message,
               "one step of a sequence: a call, a return or a fail",
               {syntax("from", FieldType::Name, "who sends it"), syntax("to", FieldType::Name, "who receives it"),
                syntax("op", FieldType::Name, "the operation called"), syntax("args", FieldType::Names, "the arguments"),
                syntax("argc", FieldType::Number, "how many arguments"), syntax("result", FieldType::Name, "the value it produces"),
                syntax("return", FieldType::Text, "what a return gives back"),
                syntax("fails", FieldType::Name, "the failure a path ends with: fail <Failure>"),
                syntax("scenario", FieldType::Name, "the scenario of the callee it follows"),
                derived("type", FieldType::Type, "the type of its target"),
                derived("from-type", FieldType::Type, "who sends it, when the sender is written"),
                derived("from-outside", FieldType::Name, "the sender written, when the behaviour does not see it and nobody designs it"),
                derived("result_type", FieldType::Type, "the type of its result"),
                derived("result_scope", FieldType::Name, "where that type resolves"),
                holdingIdentity(derived("expands", FieldType::Name, "the sequence it expands to")),
                derived("expands-path", FieldType::Names, "the path through that sequence")},
               {},
               {Kind::Sequence, Kind::Frame}});
  k.push_back({Kind::Frame,
               "a loop, alt, opt, attempt or group around the steps it holds, in the order written; an alt holds its sides as "
               "branches, an attempt its handlers; a ref stands closed for another story, over the lifelines it names",
               {syntax("kind", FieldType::Name, "loop, alt, opt, attempt, group, ref, branch for a side of an alt, handler of an attempt"),
                syntax("story", FieldType::Name, "the requirement whose story a ref stands for"),
                syntax("over", FieldType::Text, "the lifelines a ref stands over, by the names the sequence gives them"),
                syntax("condition", FieldType::Text, "its guard, as prose"),
                syntax("failure", FieldType::Name, "the failure a handler handles: on <Failure>"),
                syntax("scenario", FieldType::Name, "the scenario a loop, an opt or a branch names"),
                syntax("story-scenario", FieldType::Name, "the scenario of its story a ref stands for"),
                holdingIdentity(derived("expands", FieldType::Name, "the story a ref stands for")),
                derived("lanes", FieldType::Text, "each lifeline a ref stands over, as name=type; no type when it stands outside")},
               {},
               {Kind::Sequence, Kind::Frame}});
  k.push_back(
      {Kind::State,
       "the state machine of a class or the navigation of an interface",
       {syntax("initial", FieldType::Name, "the initial state"),
        syntax("final", FieldType::Names, "the states it ends in: a transition out of one is a contradiction"),
        syntax("transitions", FieldType::Records,
               "its transitions, one record each in the order written: from, to, event, and guard and action when written"),
        syntax("rules", FieldType::Records,
               "its states as rules over the context of its subject, one record each: state, and its literals, each with left, op and "
               "right when compared, and negated when it says not")},
       {},
       {P, M}});
  k.push_back(
      {Kind::Diagram,
       "a view asked of the model",
       {closed("kind", FieldType::Name,
               "class, sequence, state, table, requirement, interface, tour, walkthrough, calls, calltree, callers or deployment",
               {"class", "sequence", "state", "table", "requirement", "interface", "tour", "walkthrough", "calls", "calltree", "callers",
                "deployment"}),
        writtenField("title", FieldType::Text, "what a walkthrough is about, in one line"),
        writtenField("include", FieldType::Patterns, "what it shows"), writtenField("exclude", FieldType::Patterns, "what it leaves out"),
        writtenField("open", FieldType::Patterns, "the boxes it keeps open, and the way to each; alone, every other box closes"),
        writtenField("close", FieldType::Patterns,
                     "the boxes it closes, by name, prefix or kind (module, package); what a closed box holds is lifted to it"),
        writtenField("cut", FieldType::Name, "the diagram whose open and close it takes as well"),
        writtenField("depth", FieldType::Number, "how deep a sequence expands, or *"),
        writtenField("unfold", FieldType::Patterns,
                     "the calls a sequence follows: *, a box, an operation; alone, every other call is folded"),
        writtenField("fold", FieldType::Patterns, "the calls a sequence does not follow"),
        // what a drawing reads of show: and hide:, and nothing else (DS-435)
        closed(
            "show", FieldType::Names, "the extras it draws",
            {"ownership", "multiplicity", "operators", "notes", "requirements", "derived-stereotypes", "design", "verifications", "stacks",
             "rules"}),  // stacks: a callers diagram as one backtrace per way (DS-677); rules: what speaks of each class (DS-1023)
        closed("hide", FieldType::Names, "the compartments it leaves out", {"fields", "methods"}),
        writtenField("neighbours", FieldType::Number, "how many steps of neighbours it adds"),
        syntax("for", FieldType::Text, "the rows of a table: what it ranges over, as a rule does"),
        syntax("where", FieldType::Text, "the rows of a table that stay: the literals each must answer")},
       {},
       {},
       true});
  k.push_back({Kind::Rule,
               "a design statement that makes a requirement real: what it speaks about, which of them, what holds or must never happen",
               {writtenField("title", FieldType::Text, "what it states, in one sentence"),
                syntax("for", FieldType::Text, "what it speaks about: for <kind> <variable> [in <box>], ..."),
                syntax("where", FieldType::Text, "which of them: literals over the model"),
                syntax("holds", FieldType::Text, "what holds for each of them: literals over the model"),
                syntax("never", FieldType::Text, "what must never happen, instead of holds <literals> over the model"),
                writtenField("verified-by", FieldType::Names, "the tests that prove a rule the model cannot evaluate"),
                closed("severity", FieldType::Name,
                       "error, when it is not written: a breach fails the check; warning: a breach is told and the check passes",
                       {"error", "warning"}),
                writtenField("rationale", FieldType::Text, "why it is so")},
               {},
               {P, M, Kind::Class, Kind::Method, Kind::Attribute, Kind::Function, Kind::Operator}});
  k.push_back({Kind::Definition,
               "a relation derived from others: its parameters, and each case in which it holds for them",
               {writtenField("title", FieldType::Text, "what it names, in one sentence"),
                syntax("parameters", FieldType::Names, "what it takes, in order"),  // as written: d(a, b) (DS-960)
                syntax("if", FieldType::Text, "the cases in which it holds: literals over the model, one line each"),
                writtenField("rationale", FieldType::Text, "why it is so")},
               {},
               {P, M, Kind::Class}});
  // a walkthrough's steps, in the order written: what each shows, lights and says (DS-468)
  k.push_back({Kind::Step,
               "one step of a walkthrough: the diagram it shows, what it lights and the sentence it says",
               {writtenField("show", FieldType::Name, "the diagram it shows, or DIAGRAM / scenario"),
                syntax("scenario", FieldType::Name, "the scenario of the diagram's behaviour it shows, read from show:"),
                writtenField("focus", FieldType::Names, "what it is about: framed, and the rest dimmed"),
                writtenField("highlight", FieldType::Names, "what it talks to: marked, nothing dimmed"),
                writtenField("at", FieldType::Name, "what its callout points at; docked beside the drawing without it"),
                writtenField("text", FieldType::Text, "what it says, a sentence or two")},
               {},
               {Kind::Diagram}});
  // any entity or member opens a body with notes (REQ-00032-2): a note is declared on every kind, written once here
  for (KindSpec& spec : k)
    if (std::none_of(spec.fields.begin(), spec.fields.end(), [](const FieldSpec& f) { return f.name == "note"; }))
      spec.fields.push_back(kNote);
  return k;
}

RelationSpec Metamodel::rel(const std::string& kind, const std::string& meaning, std::vector<Kind> from, std::vector<Kind> to) {
  return {kind, meaning, std::move(from), std::move(to), {}};
}

RelationSpec Metamodel::made(RelationSpec relation) {
  relation.derived = true;
  return relation;
}

RelationSpec Metamodel::paired(const std::string& kind, const std::string& meaning, std::vector<std::pair<Kind, Kind>> pairs) {
  std::vector<Kind> from, to;
  for (const auto& [f, t] : pairs) {
    if (std::find(from.begin(), from.end(), f) == from.end()) from.push_back(f);
    if (std::find(to.begin(), to.end(), t) == to.end()) to.push_back(t);
  }
  return {kind, meaning, std::move(from), std::move(to), std::move(pairs)};
}

// containment first, derived from where each kind may be declared, then every other relation as declared
std::vector<RelationSpec> Metamodel::buildRelations() const {
  const Kind P = Kind::Package, M = Kind::Module, Rq = Kind::Requirement, V = Kind::Verification, Cs = Kind::Constraint;
  const Kind I = Kind::Interface, Op = Kind::Operation, Vw = Kind::View, Cl = Kind::Class, E = Kind::Enum, F = Kind::Function;
  const Kind Me = Kind::Method, A = Kind::Attribute, O = Kind::Operator, S = Kind::Sequence, Ms = Kind::Message;
  const Kind St = Kind::State, Uc = Kind::UseCase;
  return {
      containment(),
      rel("exposes", "a package or a module offers an interface", {P, M}, {I}),
      // whatever may nest an artefact may annotate it, and one source set for both (DS-217)
      rel("satisfies", "the entity satisfies a requirement", {P, M, Cl, E, F, Me, A, O, I, Op, Vw, S, St, Uc, Kind::Rule, Kind::Definition},
          {Rq}),
      rel("constrained-by", "the entity obeys a constraint", {P, M, Cl, E, F, Me, A, O, I, Op, Vw, S, St, Uc, Kind::Rule, Kind::Definition},
          {Cs}),
      rel("refines", "a requirement details another", {Rq}, {Rq}),
      rel("verifies", "a verification proves a requirement or a constraint", {V}, {Rq, Cs}),
      rel("about", "an artefact concerns the box it is declared in, where it gives its level", {Rq, V, Cs, Uc}, {}),
      // a class carries out an interface, an interface's operation a use case: no other pair (DS-226)
      paired("realises", "the entity carries out an interface, or an interface operation a use case", {{Cl, I}, {Op, Uc}}),
      rel("exercised-by", "a behaviour is run by a verification", {S}, {V}),
      paired("inherits", "a class derives from another; a use case specialises another", {{Cl, Cl}, {Uc, Uc}}),  // DS-226
      rel("bounded-by", "a template parameter is bounded by a class", {Cl}, {Cl}),
      rel("owns", "an attribute owns its value", {A}, {Cl, E}),
      rel("refs", "an attribute refers to a value it does not own", {A}, {Cl, E, I}),
      rel("shares", "an attribute shares ownership of its value", {A}, {Cl, E}),
      rel("uses", "the entity names a type", {F, Me, Op, O, S, Uc, Kind::Outcome},
          {Cl, E, I}),  // an attribute owns, refs or shares its type (DS-439)
      // a sequence is the behaviour of any of these; a state machine of a class, or of an interface (its navigation) (DS-226)
      paired("behaviour-of", "a sequence or a state machine is the behaviour of its subject",
             {{S, Cl}, {S, F}, {S, Me}, {S, Op}, {S, I}, {S, P}, {S, M}, {S, Uc}, {S, Rq}, {St, Cl}, {St, I}}),
      made(rel("calls", "a message calls an operation", {Ms}, {F, Me, Op})),
      made(rel("expands-to", "a message expands to the sequence of what it calls, a ref to the story it names", {Ms, Kind::Frame}, {S})),
      made(rel("couples-transient", "a behaviour touches a type for the length of a call", {S}, {Cl, E, F, I})),
      made(rel("couples-structural", "a behaviour reaches a type through an attribute", {S},
               {Cl, E, I})),  // an interface held by refs (DS-209)
      made(rel("on", "a transition fires on an operation", {St}, {Me, Op})),
      made(rel("does", "a transition runs an operation", {St}, {Me, Op, A})),  // an attribute that holds a function (DS-1366)
      rel("consumes", "a box depends on an interface another box offers (@consumes)", {P, M, Cl}, {I}),
      made(rel("sends", "in a scenario written between them, one participant sends a message to another", {P, M, I, Cl},
               {P, M, I, Cl, E, F})),
      rel("refers", "an annotation the language gives no meaning to", {}, {}),
      // what a walkthrough's step shows and lights (DS-468): its own meanings, not one relation with a field
      rel("shows", "a step of a walkthrough shows a diagram", {Kind::Step}, {Kind::Diagram}),
      rel("focuses", "a step of a walkthrough is about an entity: framed, the rest dimmed", {Kind::Step}, {}),
      rel("highlights", "a step of a walkthrough marks an entity it talks to", {Kind::Step}, {}),
      rel("points-at", "a step of a walkthrough anchors its callout to an entity", {Kind::Step}, {}),
  };
}

bool Metamodel::among(const std::vector<Kind>& kinds, Kind kind) {
  if (kinds.empty()) return true;
  for (Kind k : kinds) {
    if (k == kind) return true;
  }
  return false;
}

bool Metamodel::matches(const std::string& name, const std::string& key) {
  if (!name.empty() && name.back() == '*')
    return key.compare(0, name.size() - 1, name, 0, name.size() - 1) == 0 && key.size() >= name.size();
  return name == key;
}

std::string Metamodel::fieldTypeName(FieldType type) const {
  switch (type) {
    case FieldType::Text:
      return "text";
    case FieldType::Name:
      return "name";
    case FieldType::Names:
      return "names";
    case FieldType::Type:
      return "type";
    case FieldType::Params:
      return "params";
    case FieldType::Number:
      return "number";
    case FieldType::Status:
      return "status";
    case FieldType::Patterns:
      return "patterns";
    case FieldType::Records:
      return "records";
  }
  return "text";
}

std::string Metamodel::fieldSourceName(FieldSource source) const {
  switch (source) {
    case FieldSource::Written:
      return "written";
    case FieldSource::Syntax:
      return "syntax";
    case FieldSource::Derived:
      return "derived";
  }
  return "written";
}

// each kind's name, by its place in Kind: the switch is read once, here, and nameOf answers from the table. The
// kinds are numbered from 0 in the order Kind declares them, and the first number that names no kind ends it.
std::vector<std::string> Metamodel::buildNames() {
  const auto written = [](Kind kind) -> const char* {
    switch (kind) {
      case Kind::Package:
        return "package";
      case Kind::Module:
        return "module";
      case Kind::Requirement:
        return "requirement";
      case Kind::Verification:
        return "verification";
      case Kind::Interface:
        return "interface";
      case Kind::View:
        return "view";
      case Kind::Operation:
        return "operation";
      case Kind::Constraint:
        return "constraint";
      case Kind::Class:
        return "class";
      case Kind::Enum:
        return "enum";
      case Kind::Function:
        return "function";
      case Kind::Method:
        return "method";
      case Kind::Attribute:
        return "attribute";
      case Kind::Operator:
        return "operator";
      case Kind::Sequence:
        return "sequence";
      case Kind::Message:
        return "message";
      case Kind::Frame:
        return "frame";
      case Kind::State:
        return "state";
      case Kind::Diagram:
        return "diagram";
      case Kind::UseCase:
        return "usecase";
      case Kind::Outcome:
        return "outcome";
      case Kind::Rule:
        return "rule";
      case Kind::Definition:
        return "definition";
      case Kind::Step:
        return "step";
      case Kind::Deployment:
        return "deployment";
    }
    return "?";
  };
  std::vector<std::string> names;
  for (int k = 0;; ++k) {
    names.emplace_back(written(static_cast<Kind>(k)));
    if (names.back() == "?") return names;
  }
}

const std::string& Metamodel::nameOf(Kind kind) const {
  const auto at = static_cast<std::size_t>(kind);
  return names_[at < names_.size() ? at : names_.size() - 1];
}

// contains goes from a parent to a child exactly where the child may be declared: one pair per parent of each kind
RelationSpec Metamodel::containment() const {
  RelationSpec contains{"contains", "the parent holds the child", {}, {}, {}};
  for (const auto& k : kinds_) {
    for (Kind p : k.parents) {
      contains.pairs.push_back({p, k.kind});
      if (std::find(contains.from.begin(), contains.from.end(), p) == contains.from.end()) contains.from.push_back(p);
      if (std::find(contains.to.begin(), contains.to.end(), k.kind) == contains.to.end()) contains.to.push_back(k.kind);
    }
  }
  return contains;
}

const KindSpec& Metamodel::specOf(Kind kind) const {
  for (const auto& k : kinds_) {
    if (k.kind == kind) return k;
  }
  throw std::logic_error(std::string("the metamodel does not declare ") + nameOf(kind));
}

const KindSpec* Metamodel::specNamed(const std::string& name) const {
  for (const auto& k : kinds_)
    if (name == nameOf(k.kind)) return &k;
  return nullptr;
}

bool Metamodel::flagNamed(const std::string& name) const {
  for (const auto& k : kinds_)
    if (std::find(k.flags.begin(), k.flags.end(), name) != k.flags.end()) return true;
  return false;
}

const FieldSpec* Metamodel::fieldOf(Kind kind, const std::string& key) const {
  for (const auto& f : specOf(kind).fields) {
    if (matches(f.name, key)) return &f;
  }
  return nullptr;
}

const RelationSpec* Metamodel::relationOf(const std::string& kind) const {
  for (const auto& r : relations_) {
    if (r.kind == kind) return &r;
  }
  return nullptr;
}

// The annotations that mean something, the binder's table (DS-340: the metamodel's, not the manual's).
std::vector<AnnotationSpec> Metamodel::buildKnownAnnotations() {
  return {
      {"@requirement", "satisfies", "the entity answers to the requirement; on a verification, verifies it", "verifies", Kind::Requirement},
      {"@constraint", "constrained-by", "the entity obeys the constraint; on a verification, verifies it", "verifies", Kind::Constraint},
      {"@refines", "refines", "the requirement details the one named (nesting says the same)", "", Kind::Requirement},
      {"@interface", "realises", "the class carries out the interface", "", Kind::Interface},
      {"@consumes", "consumes", "the package, module or class depends on an interface another box offers", "", Kind::Interface},
      {"@verification", "exercised-by", "the sequence is run by the verification", "", Kind::Verification},
      // a capture (DS-894 C1, DS-950): the box keeps its one home, where it is declared, and is held here too
      {"@contains", "contains", "the deployment holds a module or a deployment declared elsewhere, which keeps its home there", "",
       Kind::Module},
  };
}

// any other word: kept as a link, and said (DS-210)
AnnotationSpec Metamodel::buildOtherAnnotation() {
  return {"@<any other word>", "refers", "kept as a link the language gives no meaning to, and reported (W-ANNOTATION-UNKNOWN)"};
}

// what the manual lists: the known annotations, any other word, and what an operation writes after a colon,
// which is no annotation but makes a relation the same way
std::vector<AnnotationSpec> Metamodel::buildAnnotations() const {
  std::vector<AnnotationSpec> all = known_;
  all.push_back(other_);
  // written in a requirement or a constraint, a design kind names what satisfies or obeys it, in any spec (REQ-00960-1)
  all.push_back({"@<kind> in a requirement", "satisfies",
                 "names the design entity of that kind that satisfies the requirement, in any spec: @class p@m::X, @module p@m, "
                 "@function p@m::f; a template without its arity; the relation @requirement makes written in the entity"});
  all.push_back({"@<kind> in a constraint", "constrained-by",
                 "names the design entity of that kind that obeys the constraint, in any spec; the relation @constraint makes "
                 "written in the entity"});
  all.push_back({": <UC ID> after an operation", "realises", "not an annotation: an interface operation realises the use case it names"});
  return all;
}

const AnnotationSpec& Metamodel::annotationOf(const std::string& word) const {
  for (const auto& a : known_)
    if (a.name == "@" + word) return a;
  return other_;
}

bool Metamodel::isArtefact(Kind kind) const {
  return kind == Kind::Requirement || kind == Kind::Verification || kind == Kind::Constraint || kind == Kind::UseCase;
}

bool Metamodel::joins(const RelationSpec& relation, Kind from, Kind to) const {
  if (!relation.pairs.empty()) {
    for (const auto& p : relation.pairs) {
      if (p.first == from && p.second == to) return true;
    }
    return false;
  }
  return among(relation.from, from) && among(relation.to, to);
}

}  // namespace model
}  // namespace ds
}  // namespace drift
