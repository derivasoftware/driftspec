#include "drift/ds/model/Manual.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/text/Text.hpp"
#include "drift/ds/model/Metamodel.hpp"

// The manual ds embeds (DS-79), a class of its own (DS-342): how each kind is written with a
// minimal example that checks clean, every finding code with what it means and what to do, the
// annotations that mean something and the commands with their exit codes. One source: `ds manual`
// prints it and the tests hold it to the language (every example checks clean, every code reported
// is here).

namespace drift {
namespace ds {
namespace model {

// The pages are written from the metamodel the manual is made with: the kinds with how each is written, the
// catalogue of codes and the annotations are its (DS-340, DS-341). The manual reads the metamodel and the
// metamodel never reads the manual; the commands are the manual's (DS-342).

Manual::Manual(const Metamodel& metamodel) : metamodel_(metamodel), commands_(buildCommands()), guides_(buildGuides()) {}

std::vector<CommandSpec> Manual::buildCommands() {
  return {
      {"check",
       "ds check <workspace> [--with workspace]... [--json] [-j N]",
       "the findings of a workspace, then the counts of its model",
       {{0, "no error among the findings (warnings may be)"},
        {1, "an error is among the findings"},
        {2, "bad usage, or no workspace at the path"}}},
      {"export",
       "ds export <workspace> [--with workspace]... [-j N]",
       "the model as JSON: entities, relations, findings and its metamodel",
       {{0, "the model, even with findings"}, {2, "bad usage, or no workspace at the path"}}},
      {"delta",
       "ds delta match|changes <before> <after> [-j N]",
       "two versions of a design compared: match, which element of the one before is which of the one after, each pair with what "
       "found it; changes, what changed between them read through those pairs, and W-REVISION-STALE on an approved artefact "
       "changed under its revision (JSON)",
       {{0, "matched, even with findings"}, {2, "bad usage, or no workspace at a path"}}},
      {"history",
       "ds history <workspace> [<from>..<to>] [-f html|json] [-o file] [-j N]",
       "a design's versions read from git along its first-parent line: the last one's page with every box it ever held and "
       "its steps replayed (html, the default), or the boxes' lives and one tick per step (json)",
       {{0, "read; a version that does not read is left out and named on stderr"},
        {1, "the workspace is not in a git work tree, or no version in the range reads"},
        {2, "bad usage (a range git does not know), or no workspace at the path"}}},
      {"render",
       "ds render <workspace|ir.json> [diagram] [--with workspace]... [-f html|json|csv|md|svg|text|cells|ir|layout] [-w N] [-o file] "
       "[--embed "
       "[--height N]] [--css "
       "file] [-j N]",
       "the whole model in the viewer (html, the default), its scene (json), the requirements a diagram shows or all as CSV or a "
       "Markdown table (csv, md), or one diagram drawn (svg, text, cells) or as its data (ir, layout)",
       {{0, "drawn"},
        {1, "no such diagram, or a file of the workspace does not read whole: a drawing is not made of what did not parse"},
        {2, "bad usage (a format that needs a diagram without one), or nothing to read at the path"}}},
      {"query",
       "ds query <workspace> <question> [subject] [--with workspace]... [--json] [-j N]",
       // the usage of the one table of questions, which the query reads too (DS-436, DS-474)
       "ask the model: " + usage(),
       {{0, "answered; an answer that is empty says why on stderr, in a line"},
        {1, "not a question, an identity the model does not declare, or a subject of a kind the question does not take"},
        {2, "bad usage, or no workspace at the path"}}},
      {"manual",
       "ds manual [topic] [--json]",
       "this manual: the index, a kind (class, sequence...), a finding code (W-REF-UNDECLARED...), annotations, commands or codes",
       {{0, "the page"},
        {1, "no such topic: it names the one meant if written in other capitals or one letter off, else lists them"},
        {2, "bad usage"}}},
      {"skill",
       "ds skill print | ds skill install [--dir PATH]",
       "a skill on how to use ds, made from this manual, for an agent: printed, or written as SKILL.md in "
       "~/.claude/skills/driftspec or the folder --dir names",
       {{0, "printed, or written"}, {1, "the file cannot be written"}, {2, "bad usage, or no home folder to install it in"}}},
  };
}

std::vector<Question> Manual::questions() {
  return {{"diagrams", "", "no subject"},
          {"entities", "[scope]", "a scope: something others are declared in; with * after it (shop@*), all it holds at any depth"},
          {"relations", "<identity>", "any identity"},
          {"artefacts", "<identity>", "a design element: what realises, satisfies or obeys an artefact"},
          {"behaviours", "<identity>", "what has a behaviour"},
          {"failures", "<identity>", "what a failure may escape"},
          {"shows", "<diagram>", "a diagram"},
          {"findings", "[file | identity]", "a file, or an identity: the entity and everything it holds"},
          {"coverage", "[file | identity]", "a file, or an identity: the entity and everything it holds"},
          {"coupling", "", "no subject"},
          {"names", "", "no subject"},
          {"specs", "", "no subject"},
          {"walkthroughs", "[walkthrough]", "a walkthrough: its steps in order"}};
}

std::string Manual::usage() {
  std::string out;
  for (const auto& q : questions()) out += (out.empty() ? "" : " · ") + q.name + (q.subject.empty() ? "" : " " + q.subject);
  return out;
}

const CommandSpec* Manual::commandOf(const std::string& name) const {
  for (const auto& c : commands_)
    if (c.name == name) return &c;
  return nullptr;
}

std::string Manual::indent(const std::string& text, const std::string& by) {
  std::string out;
  std::size_t start = 0;
  while (start < text.size()) {
    std::size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    out += by + text.substr(start, end - start) + "\n";
    start = end + 1;
  }
  return out;
}

std::string Manual::pad(const std::string& text, std::size_t width) {
  return text.size() >= width ? text + " " : text + std::string(width - text.size(), ' ');
}

std::string Manual::names(const std::vector<Kind>& kinds) const {
  std::string out;
  for (std::size_t i = 0; i < kinds.size(); ++i) out += (i ? ", " : "") + metamodel_.nameOf(kinds[i]);
  return out;
}

std::string Manual::kindPage(const KindSpec& k) const {
  std::string out = metamodel_.nameOf(k.kind) + " — " + k.meaning + "\n";
  out += "declared in: " + (k.parents.empty() ? std::string("the top of a file") : names(k.parents)) +
         (k.top && !k.parents.empty() ? ", or at the top" : "") + "\n\n";
  out += "How it is written\n" + indent(k.syntax, "  ") + "\n";
  if (!k.fields.empty()) {
    out += "Fields\n";
    for (const auto& f : k.fields)
      out += "  " + pad(f.name, 14) + pad(metamodel_.fieldTypeName(f.type), 9) + pad(metamodel_.fieldSourceName(f.source), 9) + f.meaning +
             (f.values.empty() ? "" : " (one of: " + drift::core::text::join(f.values, ", ") + ")") + "\n";
    out += "  (written: you write it as key: value; syntax: read from how it is declared; derived: computed by the check)\n\n";
  }
  if (!k.flags.empty()) {
    out += "Flags: ";
    for (std::size_t i = 0; i < k.flags.size(); ++i) out += (i ? ", " : "") + k.flags[i];
    out += "\n\n";
  }
  std::string from, to;
  for (const auto& r : metamodel_.relations()) {
    if (r.kind == "contains" || r.kind == "refers") continue;
    // a relation of exact pairs says, of each kind, only the kinds it joins it to (DS-226)
    std::vector<Kind> targets = r.to, sources = r.from;
    if (!r.pairs.empty()) {
      targets.clear();
      sources.clear();
      for (const auto& [f, t] : r.pairs) {
        if (f == k.kind) targets.push_back(t);
        if (t == k.kind) sources.push_back(f);
      }
    }
    for (Kind f : r.from)
      if (f == k.kind)
        from += "  " + pad(r.kind, 20) + "to " + (targets.empty() ? std::string("anything") : names(targets)) + "   " + r.meaning + "\n";
    for (Kind t : r.to)
      if (t == k.kind) to += "  " + pad(r.kind, 20) + "from " + (sources.empty() ? std::string("anything") : names(sources)) + "\n";
  }
  if (!from.empty()) out += "Relations from it\n" + from + "\n";
  if (!to.empty()) out += "Relations to it\n" + to + "\n";
  out += "Example (a workspace that checks clean)\n" + indent(k.example, "  ");
  return out;
}

std::string Manual::indexPage() const {
  std::string out =
      "ds — a software design as text: checked, drawn and asked.\n\n"
      "A workspace is a directory of .ds files, read as one model in which every entity has one identity.\n"
      "Write its high-level design (packages, interfaces), its low-level design (modules, classes, functions,\n"
      "sequences, state machines) and the artefacts about it (requirements, constraints, verifications) in it;\n"
      "then check it, look at it, ask it questions or hand it to another tool.\n\n"
      "Commands (ds manual commands for their exit codes)\n";
  for (const auto& c : commands_) out += "  " + pad(c.name, 8) + c.does + "\n";
  if (!guides_.empty()) {
    out += "\nGuides (ds manual <guide>: the language explained, with examples)\n  ";
    for (const auto& guide : guides_) out += guide.first + "  ";
    out += "\n";
  }
  out += "\nKinds you write (ds manual <kind>: how it is written, its fields and an example)\n  ";
  std::size_t column = 2;
  for (const auto& k : metamodel_.kinds()) {
    const std::string name = metamodel_.nameOf(k.kind);
    if (column + name.size() > 100) {
      out += "\n  ";
      column = 2;
    }
    out += name + "  ";
    column += name.size() + 2;
  }
  out +=
      "\n\nAlso: ds manual grammar (what goes where, identities, annotations) · ds manual annotations · ds manual codes ·\n"
      "ds manual <CODE> (E-SYNTAX, W-REF-UNDECLARED...)\n";
  return out;
}

std::string Manual::grammarPage() const {
  std::string out =
      "How a workspace is written\n\n"
      "Files\n"
      "  A workspace is every .ds file under a directory, read as one model; files may split a package or a module any way.\n"
      "  One thing per line. // starts a comment. A field is key: value to the end of its line, where // starts a\n"
      "  comment only after a space (a URL is kept whole); a longer value goes on the lines after key:, indented.\n\n"
      "Identities\n"
      "  Packages join with @, everything inside a package with ::  —  shop@store::Cart::add\n"
      "  A package reopens (package shop { } twice, or package shop@store { }); a name is resolved from the innermost\n"
      "  scope outwards, or qualified: store::Cart. Artefacts (requirements, verifications, constraints) are named by\n"
      "  their id, which ends in its revision: REQ-00001-1. The prefix (SREQ, REQ, VER, CST...) is a convention; the\n"
      "  level comes from where it is written.\n\n"
      "What goes inside what\n";
  for (const auto& k : metamodel_.kinds()) {
    std::string inside;
    for (const auto& other : metamodel_.kinds())
      for (Kind parent : other.parents)
        if (parent == k.kind) inside += (inside.empty() ? "" : ", ") + metamodel_.nameOf(other.kind);
    if (!inside.empty()) out += "  " + pad(metamodel_.nameOf(k.kind), 14) + inside + "\n";
  }
  out +=
      "  (and at the top of a file: package, diagram)\n\n"
      "Annotations\n"
      "  @<word> <ID> on a line of its own, inside the body of what it is about: a package, a module, a class, a member, a\n"
      "  function, an enum, an interface, an operation, a sequence, a requirement, a verification, a constraint.\n"
      "  ds manual annotations says which words mean something.\n\n"
      "Notes\n"
      "  note: <text> in the body of any entity or member keeps a remark with it, in the model: ds query entities shows\n"
      "  it after the title, and the export writes it. A // comment is the author's alone and is not kept.\n\n"
      "Definitions and extensions\n"
      "  A body that holds only annotations does not define the entity again: it extends one defined elsewhere.\n"
      "  A class that nothing else defines is that class, empty, carrying only its annotations; a requirement, a\n"
      "  verification or a constraint that nothing else defines is W-REF-UNDECLARED. Give the body a member, a field\n"
      "  or a value and it is a definition.\n\n"
      "Behaviour\n"
      "  A sequence is the behaviour of its subject: a method, a function, an operation, a class, an interface, a package,\n"
      "  a module, a use case, or the requirement whose story it tells, from outside: sequence Cart::add { ... }. A message\n"
      "  goes to self, an attribute, a local (local x: Type) or an earlier result: self -> stock.has(item) -> ok.\n"
      "  A scenario is one path through it, named: written apart (sequence Cart::add / out { ... }) or on a branch\n"
      "  (opt the item is out / out { ... }). A call names the scenario it enters: -> add(item) / out -> r.\n"
      "  A scenario may be written at any cut, in one block: its subject a use case or a box (sequence UC-00001-1\n"
      "  { ... }, sequence sales { ... }), its participants named as what they are, a package, a module, an interface\n"
      "  or a class, and whoever is written before the arrow sending: sales -> warehouse.take(item). A message to a\n"
      "  box is bound to the operation the box offers under that name, or is a label until that level is written.\n"
      "  The scenario of a use case is held to the behaviour below it, the one of the operation it is asked through:\n"
      "  what it says crosses between its participants has to happen below, in that order; it may leave crossings out.\n"
      "  A path ends failing where a return would go: fail ParseError, the failure's name as text, whatever the\n"
      "  mechanism. An attempt runs its steps and handles what they fail with, one on each: attempt { ... } on IoError\n"
      "  { fail LoadError } translates it, a handler that returns resolves it, a failure no handler names goes on.\n"
      "  The default path does not fail; a handler that names a scenario is the path of that failure.\n"
      "  What escapes each operation is computed: ds query <workspace> failures <operation>. A signature promises it:\n"
      "  + load(path: string) -> Book fails LoadError, ParseError, or fails nothing; an interface operation must say it.\n"
      "  An operation with no behaviour fails as its signature says, so a library call can be said to fail.\n\n"
      "The counts ds check prints\n"
      "  entities · expected (named but declared nowhere: W-REF-UNDECLARED) · relations · findings\n";
  return out;
}

std::vector<std::string> Manual::topics() const {
  std::vector<std::string> out;
  for (const auto& guide : guides_) out.push_back(guide.first);
  for (const char* topic : {"grammar", "commands", "annotations", "codes", "skill"}) out.push_back(topic);
  for (const auto& k : metamodel_.kinds()) out.push_back(metamodel_.nameOf(k.kind));
  for (const auto& c : metamodel_.codes()) out.push_back(c.code);
  return out;
}

std::string Manual::skill() const {
  // the front matter an agent reads to decide when the skill applies; the rest is the manual's own pages, so the skill
  // says what ds manual says and is never written by hand (DS-898)
  std::string out =
      "---\n"
      "name: driftspec\n"
      "description: Write, check, draw and ask software designs written in the driftspec language (.ds files) with the "
      "ds command line. Use when a folder holds .ds files, or when a design is to be written, checked, drawn or asked "
      "with ds.\n"
      "---\n\n"
      "<!-- made by ds " +
      metamodel_.version() + " from ds manual: ds skill install writes it again after ds is updated -->\n\n";
  for (const auto& guide : guides_)
    if (guide.first == "using") out += guide.second + "\n";
  out += "## Every command and its exit codes\n\n```\n" + page("commands") + "```\n\n";
  out += "## The rest of the manual\n\n`ds manual <topic>` prints one page of it. Its index:\n\n```\n" + indexPage() + "```\n";
  return out;
}

std::string Manual::page(const std::string& topic) const {
  if (topic.empty()) return indexPage();
  for (const auto& guide : guides_)
    if (guide.first == topic) return guide.second;
  if (topic == "grammar") return grammarPage();
  if (const KindSpec* k = metamodel_.specNamed(topic)) return kindPage(*k);
  if (const drift::core::finding::CodeRow<drift::ds::model::Code>* c = metamodel_.codeOf(topic))
    return c->code + " (" + metamodel_.severityOf(c->severity).name + ")\n\n" + c->meaning + "\n\nWhat to do: " + c->fix + "\n";
  if (topic == "commands") {
    std::string out;
    for (const auto& c : commands_) {
      out += c.synopsis + "\n  " + c.does + "\n";
      for (const auto& e : c.exits) out += "  exit " + std::to_string(e.first) + "  " + e.second + "\n";
      out += "\n";
    }
    return out;
  }
  if (topic == "skill") return skill();
  if (topic == "annotations") {
    std::string out = "An annotation links the entity it is written in to an artefact: @<word> <ID>.\n\n";
    for (const auto& a : metamodel_.annotations()) out += "  " + pad(a.name, 20) + pad(a.relation, 16) + a.meaning + "\n";
    return out;
  }
  if (topic == "codes") {
    std::string out;
    for (const auto& c : metamodel_.codes())
      out += "  " + pad(c.code, 26) + pad(metamodel_.severityOf(c.severity).name, 9) + c.meaning + "\n";
    return out + "\nds manual <CODE> says what to do about one.\n";
  }
  return "";
}

}  // namespace model
}  // namespace ds
}  // namespace drift
