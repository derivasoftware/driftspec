#ifndef DRIFTSPEC_MODEL_IDENTITY_HPP
#define DRIFTSPEC_MODEL_IDENTITY_HPP

#include <cstddef>
#include <string>
#include <string_view>

namespace drift {
namespace ds {
namespace model {

// How identities are written (R4, R10, R15, B1), in one place (DS-124), as three values (DS-184).
// Every package level adds its name with @, everything inside a package joins with ::; a behaviour
// is its subject's identity with ::sequence (and /scenario) or ::state; a template carries its
// arity; a diagram is diagram:NAME. An entity keeps its identity as text: these values wrap it
// where it is taken apart.

class Scope;

/// What an entity is called: p@m::C, p@m::C::run::sequence/refused, diagram:CL_Shop.
class Identity {
 public:
  explicit Identity(std::string text);
  /// A diagram's identity: CL_Shop → diagram:CL_Shop (a name already written so is kept).
  static Identity ofDiagram(const std::string& name);

  const std::string& text() const { return text_; }
  bool empty() const { return text_.empty(); }
  /// The last name: p@m::C → C, app@core → core.
  std::string lastName() const;
  /// Where it is written: p@m::C → p@m, p@m → p@, p@ → "", app@core@ → app@.
  Scope scope() const;
  /// Written with its path (@ or ::), as an entity, not a bare word.
  bool isQualified() const;
  /// Written from a package (it holds @): absolute, never resolved through scopes.
  bool isAbsolute() const;
  /// It is `outer` or lies inside it: a member (outer::x) or a scenario (outer/x).
  bool within(const Identity& outer) const;
  /// A template's identity with how many parameters it takes (R15): Repository → Repository<1>.
  Identity withArity(std::size_t arity) const;
  /// An overload's identity, its parameter types as written (DS-455): C::of → C::of(scene::SceneDocument). Written so
  /// only when two operations of one owner share a name; otherwise an operation is its bare name.
  Identity withParameters(const std::string& types) const;
  /// Without the parameter list that closes it, if any (DS-455): C::of(scene::SceneDocument) → C::of.
  Identity bare() const;
  /// Where `what` (:: or @) is found outside a parameter list, the first or the last time (DS-455): an overload's
  /// types hold :: and @ of their own (of(shop@core::Item)), which never split its identity. npos when nowhere.
  static std::size_t findOutsideParameters(const std::string& text, const std::string& what, bool last);
  /// The name of a diagram's identity: diagram:CL_Shop → CL_Shop (anything else is kept).
  std::string diagramName() const;

  /// Its behaviour: X → X::sequence, or X::sequence/scenario for a scenario written apart.
  Identity sequence(const std::string& scenario = "") const;
  /// Its state machine: X → X::state.
  Identity state() const;
  /// A scenario of this behaviour: X::sequence + s → X::sequence/s.
  Identity withScenario(const std::string& scenario) const;
  /// The behaviour it is or lies in, with its scenario: X::sequence/s::m2 → X::sequence/s; empty when none.
  Identity behaviour() const;
  /// The scenario a behaviour names after /; "" for the default one.
  std::string scenario() const;
  /// The subject of a sequence or of anything in one (its messages, its frames); empty when in none.
  Identity subject() const;
  /// The subject of a state machine X::state. Only for an entity known to be one: a member named
  /// state has the same identity, so the identity alone cannot tell them apart.
  Identity machineSubject() const;
  /// A side of an alt by its place in the order written (alt::b0, alt::b1, ...), by the identity of the alt (DS-345, DS-582).
  Identity branch(int side) const;

  bool operator==(const Identity& other) const { return text_ == other.text_; }

 private:
  static const std::string kSequence;  ///< what a sequence adds to its subject: ::sequence
  static const std::string kState;     ///< what a state machine adds to its subject: ::state
  static const std::string kDiagram;   ///< what a diagram's identity starts with: diagram:
  /// Where its sequence's own ::sequence starts: the first one followed by the end, a scenario (/) or what a sequence
  /// mints inside it (::m<n>, ::f<n>, ::b<n>), so a module or a function named sequence is no behaviour (DS-1000);
  /// npos when none.
  std::size_t sequenceAt() const;
  std::string text_;
};

/// Where a name is written: p@ (the system), app@core@ (a package), p@m, p@m::C.
class Scope {
 public:
  explicit Scope(std::string text);
  /// The scope inside a package: p → p@, app@core → app@core@ (a scope already so is kept).
  static Scope inside(const Identity& package);

  const std::string& text() const { return text_; }
  bool empty() const { return text_.empty(); }
  /// `name` written here: p@ + C → p@C, p@m + C → p@m::C, "" + p → p.
  Identity qualify(const std::string& name) const;
  /// The scope outside: p@m::C → p@m, p@m → p@, p@ → "", app@core@ → app@.
  Scope outer() const;
  /// The innermost package scope it lies in: p@m::C → p@, app@core@m → app@core@, C → "".
  Scope package() const;
  /// The package of a scope's text, as package() gives it, read in place (DS-764): a view of `text`.
  static std::string_view packageOf(const std::string& text);
  static std::string_view packageOf(const std::string&& text) = delete;  // a view of a temporary would be left dangling
  /// The box it names: a package scope p@ names the package p; any other scope names itself.
  Identity box() const;
  /// The system's: the outermost package scope (p@).
  bool isSystem() const;
  /// How long the scope outside `text` is: it is always the start of `text`, so a walk out of a scope can cut its own
  /// text in place instead of building each outer scope anew (DS-1232).
  static std::size_t outerLength(const std::string& text);

  bool operator==(const Scope& other) const { return text_ == other.text_; }

 private:
  /// The scope outside `text`: one step out of a member, out of a package, or out of the system to "".
  static std::string outerOf(const std::string& text);
  std::string text_;
};

/// A process artefact's name, PREFIX(-PART)*-NUMBER with or without its revision (R5): REQ-00001-2.
class ArtefactName {
 public:
  explicit ArtefactName(std::string text);
  /// Whether a name is written as an artefact's.
  static bool matches(const std::string& text);
  /// How many parts an identity has as an artefact's name (1 bare, 2 with a revision, else none) and where its last dash
  /// is: the one count NameForm reads (DS-734).
  static int partsOf(const std::string& text, std::size_t* lastDash) { return numberParts(text, lastDash); }

  const std::string& text() const { return text_; }
  /// REQ-00001-2 carries its revision, REQ-00001 does not.
  bool hasRevision() const;
  /// Without its revision: REQ-00001-2 → REQ-00001 (anything else is kept).
  ArtefactName withoutRevision() const;
  /// A name's text without its revision, as withoutRevision() gives it, read in place (DS-764): a view of `text`.
  static std::string_view stemOf(const std::string& text);
  static std::string_view stemOf(const std::string&& text) = delete;  // a view of a temporary would be left dangling

  bool operator==(const ArtefactName& other) const { return text_ == other.text_; }

 private:
  /// Whether `text` is written PREFIX(-PART)*-NUMBER-REVISION (REQ-00001-2, DS-C-0001-0).
  static bool writtenWithRevision(const std::string& text);
  /// Whether `text` is written PREFIX(-PART)*-NUMBER, with no revision.
  static bool writtenBare(const std::string& text);
  /// How many number parts follow the letter parts of `text` (REQ-00001-2: two), or -1 when `text` is not
  /// written as uppercase letter parts then number parts between single dashes; `lastDash`, when given,
  /// takes where the last dash is.
  static int numberParts(const std::string& text, std::size_t* lastDash);
  std::string text_;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_IDENTITY_HPP
