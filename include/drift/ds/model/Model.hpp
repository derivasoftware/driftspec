#ifndef DRIFTSPEC_MODEL_MODEL_HPP
#define DRIFTSPEC_MODEL_MODEL_HPP

#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "drift/core/finding/Finding.hpp"
#include "drift/core/finding/Location.hpp"
#include "drift/core/rules/FormulaOf.hpp"
#include "drift/ds/model/Code.hpp"
#include "drift/ds/model/Derived.hpp"
#include "drift/ds/model/EntityLookup.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Index.hpp"
#include "drift/ds/model/Severity.hpp"
#include "drift/ds/model/Specs.hpp"

namespace drift {
namespace ds {
namespace model {

/// The kinds of entity the language declares.
enum class Kind {
  Package,
  Module,
  Requirement,
  Verification,
  Interface,
  Operation,
  View,
  Constraint,
  Class,
  Enum,
  Function,
  Method,
  Attribute,
  Operator,
  Sequence,
  Message,
  Frame,
  State,
  Diagram,
  UseCase,
  Outcome,
  Rule,
  Definition,
  Step,       ///< one step of a walkthrough (DS-468)
  Deployment  ///< what is built and shipped: a library, an executable or a bundle (DS-894 D1, DS-950)
};

class Metamodel;

/// One declared (or expected, R6) entity of the workspace.
/// One parameter as the binder read it: its name and its type as written (a template's: its name and bound), and the
/// default a call may leave it as, as written; "" when it has none (DS-333).
struct Param {
  std::string name;
  std::string type;
  std::string defaultValue;
};

/// One transition of a state machine as it is written (DS-384): from a state to another on an event, with the guard
/// that may stop it and the action it sends, each as written; "" when it has none.
struct WrittenTransition {
  std::string from;
  std::string to;
  std::string event;
  std::string guard;   ///< the condition between [ ], without them
  std::string action;  ///< the event it sends: / action
  drift::core::finding::Location location;
};

/// One literal of a state's rule as it is written: a name of the context, alone or compared with a value; not turns it.
struct RuleLiteral {
  bool negated = false;
  std::string left;
  std::string op;  ///< "=", "!=", or "" for a name alone
  std::string right;
};

/// A state a rule computes, as it is written (DS-249, DS-384): the state and the literals that all hold in it.
struct WrittenRule {
  std::string state;
  std::vector<RuleLiteral> literals;
  drift::core::finding::Location location;
};

struct Entity {
  Kind kind = Kind::Package;
  std::string id;     ///< identity: qualified name, or the artefact id
  std::string name;   ///< the simple name as written
  std::string scope;  ///< qualified name of the enclosing scope ("" at top)
  std::map<std::string, std::string> fields;
  std::vector<std::string>
      flags;  ///< modifiers with semantics (R19): abstract, static, const, owns, refs, shares, many, optional, dataclass, constructor
  std::vector<Param> params;      ///< read once from the syntax: an operation's parameters, a template's parameters
  std::vector<std::string> args;  ///< read once from the syntax: a message's arguments, as written
  /// read once from the syntax, a state machine's: its transitions and its rules, one record each, in the order written
  /// (DS-384); never joined into a field and split again
  std::vector<WrittenTransition> transitions;
  std::vector<WrittenRule> rules;
  drift::core::finding::Location location;
  bool expected = false;  ///< referenced somewhere but declared nowhere

  bool has(const std::string& flag) const;
  /// The parameters a call must pass: those written with no default (DS-333).
  int required() const;
  /// Whether argc arguments are a call of it: at least its required parameters, at most all of them (DS-333).
  bool takes(int argc) const;
  /// The value of a field; "" when it does not carry it.
  const std::string& field(const std::string& key) const;
  /// Whether a field is written as a whole number an int holds (`depth: 3`), read into out_number: the one
  /// reading of a number field. False, out_number untouched, when it is not written, holds anything but the
  /// digits 0 to 9 or is too large for an int; then it is no number, and never an abort (DS-337).
  bool number(const std::string& key, int& out_number) const;
};

/// A typed relation between two identities.
struct Relation {
  std::string kind;  ///< contains, refines, verifies, realises, inherits, uses, owns, refs, shares, instantiates, ...
  std::string from;
  std::string to;
  drift::core::finding::Location location;
  std::string multiplicity;  ///< for owns/refs/shares: "1", "0..1" or "*" (R16); empty otherwise
  /// a contains written with @contains (DS-894 C1, DS-950): the container holds a box whose home is elsewhere. It is
  /// the same contains to every reader; the tree alone tells it from a home, so a box has one parent there (I2)
  bool capture = false;
};

/// One binding that breaks a rule (DS-108): its ranges and where as bound, and for a never the answer
/// that breaks it; where the finding sits.
struct Breach {
  std::vector<std::pair<std::string, std::string>> bindings;
  std::vector<std::pair<std::string, std::string>> witness;
  drift::core::finding::Location location;
};

/// What a term of a literal is (DS-347): an entity (a qualified name), a variable (a bare name) or a value (a number or
/// a string), one of the three.
enum class TermKind { Entity, Variable, Value };

/// One term of a literal: a variable (a bare name), an entity (a qualified name) or a value (a number
/// or a string), as written.
struct Term {
  std::string text;
  TermKind kind = TermKind::Entity;
  std::string field = {};     ///< the field read of what the variable is bound to (`r.status`); "" for the entity itself
  std::string property = {};  ///< what the entity bound is, read as a function: name, id or kind (DS-403); "" for none
};

/// One literal of a rule or a definition (DS-94): a relation of the metamodel, a kind, containment,
/// (in)equality or a definition applied to terms; negated when written after `not`.
/// How a literal reads: a relation, a kind, containment, a comparison, a definition applied or the
/// literal argument a call passes; a value that matches a pattern, and a member's flag (DS-403); a value among the
/// names a list field holds, has(x.f, v) (DS-1142).
enum class LiteralForm { Relation, Kind, In, Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual, Call, Arg, Matches, Flag, Has };

struct Literal {
  LiteralForm form = LiteralForm::Relation;
  bool negated = false;
  std::string name;  ///< the relation, the kind, the definition or the parameter (arg), as written
  std::vector<Term> terms;
  drift::core::finding::Location location;
};

/// What a range of `for` binds: every entity of a kind, or of any of several (DS-1143), optionally inside a box.
struct Range {
  std::vector<std::string> kinds;  ///< as written, one or more: `function|method`
  std::string variable;
  std::string scope;  ///< as written; "" for the whole model
  drift::core::finding::Location location;
};

/// How a column of a table reads its cell (DS-347): a field of the row, what the row is (name, id or kind), what is
/// related to it, or whether it holds.
enum class ColumnForm { Field, Property, Related, Holds };

/// One column of a table (DS-268): a field of the row, what is related to the row, or a yes/no.
struct Column {
  std::string name;
  ColumnForm form = ColumnForm::Field;
  std::string variable;  ///< the row's variable (field, property) or the one shown (related)
  std::string field;     ///< the field read
  std::string property;  ///< what is read of the entity, as a rule reads it: name, id or kind (DS-437)
  std::vector<Literal> body;
  drift::core::finding::Location location;
};

/// A table as the model answers it: the headings and, per row, a cell under each.
struct Tabulated {
  std::vector<std::string> columns;
  std::vector<std::vector<std::string>> rows;
  std::vector<std::vector<std::string>> kinds;  ///< how each cell reads: "" plain, "against" a no, "none" empty
  std::vector<std::string> ids;                 ///< what each row stands for: its first for's entity (DS-921)
};

/// One clause line of a rule or a definition as written (DS-1019): its key (for, where, holds, never, if), where the
/// line is written, and where each of its parts is, a range of for or a literal of the others, in the order written.
struct WrittenClause {
  std::string key;
  drift::core::finding::Location location;
  std::vector<drift::core::finding::Location> parts;
};
/// What a rule or a definition says, read from its syntax and never from prose.
struct Formula {
  std::vector<Range> ranges;                 ///< a rule's for
  std::vector<Literal> where;                ///< a rule's where; a table's, with those its columns say (REQ-00754-1)
  std::vector<Literal> filter;               ///< a table's where without those its columns say: what filters its rows
  std::vector<std::vector<Literal>> claims;  ///< a rule's holds or never lines (one is expected)
  bool never = false;                        ///< the claim is a never
  std::vector<std::string> parameters;       ///< a definition's parameters
  std::vector<std::vector<Literal>> cases;   ///< a definition's if lines
  std::vector<Column> columns;               ///< a table's columns
  /// every clause line, in the order written: one per text the fields join with "; " under its key (DS-1019)
  std::vector<WrittenClause> written;
  /// what the formula is, a rule, a definition or a table, set by the binder from the entity it is written in, so the
  /// engine never asks the model's kind (DS-1201 T4-0, the core's FormulaOf)
  drift::core::rules::FormulaOf of = drift::core::rules::FormulaOf::Rule;
};

/// The resolved workspace: entities by identity, relations and findings, written in the language of the metamodel
/// it is given, which outlives it (DS-341).
class Model {
 public:
  explicit Model(const Metamodel& metamodel) : metamodel_(&metamodel) {}
  /// The specs it is read from (REQ-00906-1), set before anything is bound: what an artefact written in a file is.
  void readFrom(Specs specs) { specs_ = std::move(specs); }
  const Specs& specs() const { return specs_; }
  /// A spec a name or an artefact written in the files points into, and that was not read (REQ-00910-1).
  void referUnread(const std::string& spec) {
    if (!spec.empty()) unread_.insert(spec);
  }
  /// The specs written names point into and that were not read, by name (REQ-00910-1).
  const std::set<std::string>& unread() const { return unread_; }
  /// A message whose call goes into a spec that was not read: what it calls, and so what it fails with, is unknown
  /// (REQ-00961-1).
  void callUnread(const std::string& message) { callsUnread_.insert(message); }
  bool callsUnread(const std::string& message) const { return callsUnread_.count(message) > 0; }
  /// whether any call reaches into a spec not read: a design read alone or whole has none (REQ-00961-1)
  bool anyCallUnread() const { return !callsUnread_.empty(); }
  /// An operation whose behaviour reaches such a call: the failures that escape it are not all known (REQ-00961-1).
  void failuresUnknown(const std::string& operation) { failuresUnknown_.insert(operation); }
  bool failuresKnown(const std::string& operation) const { return failuresUnknown_.count(operation) == 0; }
  /// An artefact whose @<kind> link (@class X in a requirement) names an entity of a spec that was not read: satisfied there, as far as
  /// anyone can tell, so never "unrealised" (REQ-00961-1).
  void satisfiedUnread(const std::string& artefact) { satisfiedUnread_.insert(artefact); }
  const std::set<std::string>& satisfiedUnread() const { return satisfiedUnread_; }
  /// An entity enters the model, or meets the one it keeps under that identity (R6, DS-222): what the model
  /// keeps comes back to be read. Only annotate and refine change it afterwards (DS-346).
  /// The entity is kept as it is handed: a caller that gives it up (a temporary, a std::move) hands it over, uncopied
  /// (DS-726, REQ-00380-1).
  const Entity& declare(Entity entity);
  const Entity* find(std::string_view id) const;  // by a view: a stem is looked up in place (DS-734)
  /// Write a field of an entity the model keeps: the binder's from the syntax, the checker's derived. Only the
  /// field changes; what the entity is indexed by (its identity, scope, kind, name and expected) stays (DS-346).
  void annotate(const std::string& id, const std::string& key, const std::string& value);
  /// Take a field off an entity the model keeps, as a derived field left with nothing to say (DS-1193); the rest of
  /// the entity stays as annotate leaves it.
  void unannotate(const std::string& id, const std::string& key);
  /// A field of a package or a module declared again (DS-989): one absent is taken, a value it already says (one of
  /// its comma parts) is kept once, another is joined after it, "cpp, python", for the checks to read.
  void addUp(const std::string& id, const std::string& key, const std::string& value);
  /// What a later declaration says of an entity the model keeps: the body of a class refining an operator its
  /// header set declared. Its fields and flags join, its parameters replace any, and it is found where the later
  /// one is written; nothing it is indexed by changes (DS-346).
  void refine(const Entity& later);
  /// The relation is kept as it is handed, uncopied when the caller gives it up (DS-726, REQ-00380-1).
  void relate(Relation relation);
  void report(const drift::core::finding::Finding& finding);
  /// Give an entity a new identity, carrying its members (scope) and relations along.
  /// Returns false, reporting E-DUPLICATE-IDENTITY, when the new identity is already declared.
  bool rename(const std::string& from, const std::string& to);

  const std::map<std::string, Entity>& entities() const { return entities_; }
  const std::vector<drift::core::finding::Finding>& findings() const { return findings_; }
  /// What is not yet written, kept apart from the findings: absence is no finding (DS-216); ds query coverage asks it.
  const std::vector<drift::core::finding::Finding>& coverage() const { return coverage_; }
  /// Every finding whose code the metamodel calls coverage leaves the findings for the coverage, marked so, each
  /// list in the order reported (DS-216).
  void cover();
  /// The findings that only echo what files that do not parse, or are not UTF-8, leave out of the model go: everything
  /// else said in those files, and every name declared nowhere. What says the files are broken stays (DS-304, DS-411).
  void withdrawEchoes(const std::set<std::string>& broken);
  /// The findings, and the coverage, in the order of where they are written: by file, then by line, and on one line
  /// by code, then by message (DS-382). Neither depends on the order the steps of the check ran in.
  void sortFindings();
  /// The relations in an order the files' order does not decide: by what they leave, then as stated (DS-349).
  void orderRelations();
  /// What the rules and definitions say, by the identity of each.
  const std::map<std::string, Formula>& formulas() const { return formulas_; }
  void state(const std::string& id, const Formula& formula) { formulas_[id] = formula; }
  /// The bindings that break each rule, by the rule's identity, as the evaluator found them.
  const std::map<std::string, std::vector<Breach>>& breaches() const { return breaches_; }
  void breach(const std::string& rule, const Breach& breach) { breaches_[rule].push_back(breach); }
  /// What each rule speaks of, by the rule's identity (DS-271): every entity one of its ranges covers, each kind in its
  /// scope, as the evaluator walked them; its where does not narrow it.
  const std::map<std::string, std::set<std::string>>& speaks() const { return speaks_; }
  void speak(const std::string& rule, const std::string& entity) { speaks_[rule].insert(entity); }
  /// The tables the checker answered, by diagram (DS-268).
  const std::map<std::string, Tabulated>& tables() const { return tables_; }
  /// The table the checker answered for a diagram, in place of any it answered before.
  void tabulate(const std::string& diagram, const Tabulated& table) { tables_[diagram] = table; }
  /// The questions the model answers by identity, with no pass over it (DS-171).
  Index index() const { return Index(*this); }
  /// What a reader works out from the whole model and asks for again, under the reader's own key (DS-926): kept until
  /// an entity or a relation changes (declare, annotate, refine, relate, rename), the model reading none of it; null
  /// when none is kept.
  std::shared_ptr<const void> derived(const std::string& key) const;
  /// Keep what a reader worked out from the model, under its key, until an entity or a relation changes.
  void keep(const std::string& key, std::shared_ptr<const void> value) const;

 private:
  friend class Index;
  /// A behaviour is named after its subject: X::state, X::run::sequence (DS-222).
  static bool behaviour(Kind kind);
  /// The entity kept under an identity, to change; a defect of ds when none is kept.
  Entity& held(const std::string& id);
  /// E-DUPLICATE-IDENTITY: `entity` would take `id`, which `first` already holds.
  void reportDuplicate(const Entity& entity, const std::string& id, const Entity& first);
  /// "a package", "an interface": the word with its article, for a message.
  static std::string articled(const std::string& word);
  /// The relations as the model keeps them: read through index(), the one way in for a reader.
  const std::vector<Relation>& relations() const { return relations_; }
  /// An entity enters what is indexed, or leaves it.
  void indexEntity(const Entity& entity, bool enters);
  /// Everything indexed, built again from the entities and the relations (after a rename).
  void indexAgain();
  /// Never null: a model is always written in one. Its own, for what it declares, relates, renames and covers; a
  /// reader of the model is handed the metamodel by whoever holds it (DS-351).
  const Metamodel* metamodel_;
  std::map<std::string, Entity> entities_;
  mutable EntityLookup lookup_;  ///< entities_ by identity in constant time; a const question builds it (DS-703)
  std::vector<Relation> relations_;
  std::vector<drift::core::finding::Finding> findings_;
  std::vector<drift::core::finding::Finding> coverage_;
  std::map<std::string, Formula> formulas_;
  std::map<std::string, std::vector<Breach>> breaches_;
  std::map<std::string, std::set<std::string>> speaks_;
  std::map<std::string, Tabulated> tables_;
  mutable Indexed indexed_;  ///< kept in step by declare, relate and rename; its tree is built when asked
  /// the specs it was read from (REQ-00906-1): one, unnamed, unless a workspace was given others
  Specs specs_;
  /// the specs written names point into that were not read (REQ-00910-1)
  std::set<std::string> unread_;
  /// the messages whose call goes into a spec that was not read (REQ-00961-1)
  std::set<std::string> callsUnread_;
  /// the operations whose escaping failures are not all known (REQ-00961-1)
  std::set<std::string> failuresUnknown_;
  /// the artefacts a link names a realiser for in a spec that was not read (REQ-00961-1)
  std::set<std::string> satisfiedUnread_;
  mutable Derived derived_;  ///< readers' answers, dropped on an entity or relation change, never copied or moved (DS-926)
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_MODEL_HPP
