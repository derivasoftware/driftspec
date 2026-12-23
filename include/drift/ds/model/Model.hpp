#ifndef DRIFTSPEC_MODEL_MODEL_HPP
#define DRIFTSPEC_MODEL_MODEL_HPP

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "drift/core/finding/Finding.hpp"
#include "drift/core/finding/Location.hpp"
#include "drift/core/rules/Breach.hpp"
#include "drift/core/rules/Formula.hpp"
#include "drift/core/rules/FormulaOf.hpp"
#include "drift/core/rules/Tabulated.hpp"
#include "drift/ds/model/Code.hpp"
#include "drift/ds/model/Derived.hpp"
#include "drift/ds/model/EntityLookup.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Index.hpp"
#include "drift/ds/model/Names.hpp"
#include "drift/ds/model/Relation.hpp"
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
  Deployment  ///< what is built and shipped: a library, an executable or a bundle (DS-894, DS-950)
};

class Metamodel;

/// A style block as written (DS-1336): where it is, and its text from just after its opening brace to just before its
/// closing one, the presentation layer's rules driftcore reads.
struct StyleBlock {
  drift::core::finding::Location location;
  std::string text;
};

/// One declared (or expected) entity of the workspace.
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

/// A field where it is written: its key, the place of the whole of it, from its key to the end of its value, and the
/// place of its value; a value left empty is the place right after the colon.
struct FieldPlace {
  std::string key;
  drift::core::finding::Location location;
  drift::core::finding::Location value;
};

struct Entity {
  Kind kind = Kind::Package;
  std::string id;     ///< identity: qualified name, or the artefact id
  std::string name;   ///< the simple name as written
  std::string scope;  ///< qualified name of the enclosing scope ("" at top)
  std::map<std::string, std::string> fields;
  /// each `key: value` of its body where it is written, in order (REQ-01772-1): a key written twice is two of them, and
  /// a box reopened in another file has those of each. What ds derives or reads from the rest of the syntax has none.
  std::vector<FieldPlace> written;
  std::vector<std::string>
      flags;  ///< modifiers with semantics: abstract, static, const, owns, refs, shares, many, optional, dataclass, constructor
  std::vector<Param> params;      ///< read once from the syntax: an operation's parameters, a template's parameters
  std::vector<std::string> args;  ///< read once from the syntax: a message's arguments, as written
  /// read once from the syntax, a state machine's: its transitions and its rules, one record each, in the order written
  /// (DS-384); never joined into a field and split again
  std::vector<WrittenTransition> transitions;
  std::vector<WrittenRule> rules;
  drift::core::finding::Location location;
  bool expected = false;  ///< referenced somewhere but declared nowhere

  /// The entity in one number, read from every member above (DS-1255): two that differ in any member differ here but
  /// by a 64-bit collision. What a binder found of an entity is kept as this, not as a copy. A member added above is
  /// added to it.
  std::size_t fingerprint() const;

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

/// The resolved workspace: entities by identity, relations and findings, written in the language of the metamodel
/// it is given, which outlives it (DS-341).
class Model {
 public:
  /// `names`, when given, is the store the models of one run share (DS-1322); else the model makes its own.
  explicit Model(const Metamodel& metamodel, std::shared_ptr<Names> names = nullptr)
      : metamodel_(&metamodel), names_(names ? std::move(names) : std::make_shared<Names>()) {}
  /// Every name its relations keep, each once at an address that never moves; shared with its copies and with the
  /// other models of its run, and open to any part of ds that would hold a name the same way (DS-1322).
  Names& names() const { return *names_; }
  const std::shared_ptr<Names>& sharedNames() const { return names_; }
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
  /// A style block of a file read (DS-1336), after the ones before it.
  void style(StyleBlock block) { styles_.push_back(std::move(block)); }
  /// The style blocks of the files read, in the order they were bound.
  const std::vector<StyleBlock>& styles() const { return styles_; }
  const std::set<std::string>& satisfiedUnread() const { return satisfiedUnread_; }
  /// An entity enters the model, or meets the one it keeps under that identity (DS-222): what the model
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
  /// Where fields of an entity the model keeps are written, when they are read after it is declared, as a member's.
  void place(const std::string& id, const std::vector<FieldPlace>& written);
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
  const std::map<std::string, drift::core::rules::Formula>& formulas() const { return formulas_; }
  void state(const std::string& id, const drift::core::rules::Formula& formula) { formulas_[id] = formula; }
  /// The bindings that break each rule, by the rule's identity, as the evaluator found them.
  const std::map<std::string, std::vector<drift::core::rules::Breach>>& breaches() const { return breaches_; }
  void breach(const std::string& rule, const drift::core::rules::Breach& breach) { breaches_[rule].push_back(breach); }
  /// What each rule speaks of, by the rule's identity (DS-271): every entity one of its ranges covers, each kind in its
  /// scope, as the evaluator walked them; its where does not narrow it.
  const std::map<std::string, std::set<std::string>>& speaks() const { return speaks_; }
  void speak(const std::string& rule, const std::string& entity) { speaks_[rule].insert(entity); }
  /// The tables the checker answered, by diagram (DS-268).
  const std::map<std::string, drift::core::rules::Tabulated>& tables() const { return tables_; }
  /// The table the checker answered for a diagram, in place of any it answered before.
  void tabulate(const std::string& diagram, const drift::core::rules::Tabulated& table) { tables_[diagram] = table; }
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
  /// The relations were put in another order: what is indexed by position follows them, each list linked again in the
  /// new order; the entities, which did not move, are not entered again (DS-1234, DS-1256).
  void indexMoved();
  /// A relation at `position` joins the lists of its ends and its kind (DS-1256).
  void link(const Relation& relation, std::uint32_t position);
  /// Never null: a model is always written in one. Its own, for what it declares, relates, renames and covers; a
  /// reader of the model is handed the metamodel by whoever holds it (DS-351).
  const Metamodel* metamodel_;
  std::shared_ptr<Names> names_;  ///< never null; a copy of the model shares it (DS-1322)
  std::map<std::string, Entity> entities_;
  mutable EntityLookup lookup_;  ///< entities_ by identity in constant time; a const question builds it (DS-703)
  std::vector<Relation> relations_;
  std::vector<drift::core::finding::Finding> findings_;
  std::vector<drift::core::finding::Finding> coverage_;
  std::map<std::string, drift::core::rules::Formula> formulas_;
  std::map<std::string, std::vector<drift::core::rules::Breach>> breaches_;
  std::map<std::string, std::set<std::string>> speaks_;
  std::map<std::string, drift::core::rules::Tabulated> tables_;
  mutable Indexed indexed_;  ///< kept in step by declare, relate and rename; its tree is built when asked
  /// how many times the relations or their positions moved: relate, rename and orderRelations count; a range read in
  /// place checks it in a debug build, so a walk across a change fails instead of reading what moved (DS-1258)
  std::size_t relationsMoved_ = 0;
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
  /// the style blocks of the files read (DS-1336)
  std::vector<StyleBlock> styles_;
  mutable Derived derived_;  ///< readers' answers, dropped on an entity or relation change, never copied or moved (DS-926)
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_MODEL_HPP
