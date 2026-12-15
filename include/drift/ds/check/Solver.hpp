#ifndef DRIFTSPEC_CHECK_SOLVER_HPP
#define DRIFTSPEC_CHECK_SOLVER_HPP

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "drift/ds/check/CompiledBody.hpp"
#include "drift/ds/check/DistinctAnswers.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/check/FreshRows.hpp"
#include "drift/ds/check/Variables.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// Answers the body of a formula over the facts (REQ-00096-1, DS-380): every binding of its variables that makes each
/// literal true, the most bound ready literal first. It reads the facts and never the model, so the rule engine runs
/// over facts alone.
///
/// A binding is a vector with one slot per variable of the formula (DS-381), in the order Variables gives them: each
/// slot points at the text its variable is bound to, or is null while unbound. What a slot points at lives in the facts
/// or among the solver's own texts, and neither moves while the evaluation runs, so a candidate copies a few pointers
/// and never a string.
class Solver {
 public:
  explicit Solver(const Facts& facts) : facts_(facts), empty_(text("")) {}

  /// Every answer of `body` that extends `bindings`, bindings of `variables`; `first` stops at the first one.
  /// `selective` breaks a tie between literals equally bound by the fewest facts each could answer from (DS-707): the
  /// same answers, in another order, so only a caller that reads them as a set asks for it.
  std::vector<std::vector<const std::string*>> solve(const std::string& owner, const std::vector<model::Literal>& body,
                                                     const Variables& variables, const std::vector<const std::string*>& bindings,
                                                     bool first, bool selective = false) const;
  /// One answer of `body` for each binding of `slots`, solved selectively: every other way to a binding of them already
  /// answered is left where it is met (REQ-00720-1).
  /// With `fresh`, one of its calls reads only those tuples, and is answered first (REQ-00755-1).
  /// The answers are kept in `out_answers`, told apart by its slots, in the order they are found (DS-885).
  void solveDistinct(const std::string& owner, const std::vector<model::Literal>& body, const Variables& variables,
                     DistinctAnswers& out_answers, const FreshRows* fresh = nullptr) const;
  /// Whether a literal tests what is bound and binds nothing: a comparison (!=, <, <=, >, >=), a match against a pattern,
  /// a member's flag (DS-403) or a value among a list's names (DS-1142); it tests only what positive literals bind.
  static bool compares(model::LiteralForm form);
  /// Whether `list`, a list field as a comparison reads it ("str, list, dict"), holds `value` among its names, each
  /// compared whole: dict is one of "str, dict" and not of "Dictionary" (DS-1142).
  static bool holds(std::string_view list, std::string_view value);
  /// A number written as such, read whole: 150, -2.5; anything else is not one.
  static bool number(const std::string& text, double& out_number);
  /// How a field's text reads in a comparison: a number as it is, any other text as a string written in quotes, the
  /// way a value is written in a rule (DS-268). One place, for the solver and an index over equal fields (DS-940).
  static std::string asCompared(const std::string& field);
  /// How many steps its solves have taken: a body looked at for its next literal, or a candidate tried for a literal
  /// (CST-00719-1). The same design always takes the same.
  std::size_t steps() const { return steps_; }

 private:
  /// The body compiled for `owner`, once, kept by the body's address alone.
  const CompiledBody& compiled(const std::string& owner, const std::vector<model::Literal>& body, const Variables& variables) const;
  /// The answers of what is left of `body`, extending `work`: one binding the search binds, continues and undoes
  /// (DS-401), the literals done marked and unmarked; false once `first` has its answer.
  bool solveFrom(const std::string& owner, const std::vector<model::Literal>& body, const CompiledBody& compiled, std::vector<bool>& done,
                 std::vector<const std::string*>& work, bool first, bool selective, DistinctAnswers* distinct, const FreshRows* fresh,
                 std::vector<std::vector<const std::string*>>& out_answers) const;
  /// What answering a literal next costs, as the facts count it (DS-707): nothing for a test, one for a lookup from what
  /// is bound, else the pairs of its relation, the entities of its kind or the tuples of the definition it applies; the
  /// most there is for what it cannot count.
  std::size_t extent(const model::Literal& literal, const CompiledBody& compiled, std::size_t at,
                     const std::vector<const std::string*>& bindings) const;
  /// Whether a literal can be answered with what is bound; `slots` its terms' slots.
  static bool ready(const model::Literal& literal, const std::vector<int>& slots, const std::vector<const std::string*>& bindings);
  /// Each answer of one literal, as it reads positively, bound into `work` while `next` continues and undone after
  /// it, in the order the facts give them (DS-401); false when `next` stops the search. Nothing is copied per answer.
  /// `at` is the literal's place in the compiled body: its terms' slots and constants, and its call's definition.
  template <class Next>
  bool answers(const std::string& owner, const model::Literal& literal, const CompiledBody& compiled, std::size_t at,
               const FreshRows* fresh, std::vector<const std::string*>& work, Next&& next) const;
  /// What a term stands for under `bindings`: a value as written, a bound variable (or a field of it), a constant;
  /// null for a variable not bound yet. `slot` is the term's and `constant` what it stands for when it is a constant,
  /// as compiled.
  const std::string* value(const model::Term& term, int slot, const std::string* constant,
                           const std::vector<const std::string*>& bindings) const;
  /// What the call at `at` applies holds, null while nothing is derived for it: held once found (DS-885).
  const drift::core::rules::Extension* extensionOf(const CompiledBody& compiled, std::size_t at) const;
  bool unify(const model::Term& term, int slot, const std::string* constant, const std::string* entity,
             std::vector<const std::string*>& out_bindings) const;
  /// A text the solver computes or reads from outside the facts, kept once among its own texts.
  const std::string* text(const std::string& text) const { return &*texts_.insert(text).first; }
  /// A value written in a sequence: a number or a string, not a name.
  static bool literal(const std::string& text);
  /// Whether `a` and `z` stand in the comparison: numbers as numbers, anything else equal or not as written.
  static bool compare(model::LiteralForm form, const std::string& a, const std::string& z);

  const Facts& facts_;
  mutable std::unordered_set<std::string> texts_;  ///< what the solver binds from outside the facts: an element never moves
  const std::string* empty_;                       ///< the empty text among them, looked up once (DS-885)
  mutable std::unordered_map<const void*, CompiledBody>
      compiled_;                   ///< each body compiled, by its address, kept with what it was compiled from
  mutable std::size_t steps_ = 0;  ///< counted, never read by a solve
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_SOLVER_HPP
