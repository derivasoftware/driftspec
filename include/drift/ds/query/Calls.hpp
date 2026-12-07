#ifndef DRIFTSPEC_QUERY_CALLS_HPP
#define DRIFTSPEC_QUERY_CALLS_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace query {

/// A declared function a call hands in as an argument (DS-691): it, and the parameter of the callee it goes to.
struct Handed {
  std::string function;   ///< the function handed in, by identity (`inih@ini::ini_reader_string`)
  std::string parameter;  ///< the callee's parameter it is handed to (`reader`)
};

/// One call a behaviour makes, as its sequence writes it (DS-674).
struct Call {
  std::string message;                 ///< the message's identity
  std::string callee;                  ///< what it calls, when the design declares it: a function, a method, an operation
  std::string through;                 ///< the parameter it is made through (`handler`); "" for a direct call
  std::string written;                 ///< what it calls as written: `fopen`, `handler.call`
  std::vector<std::string> fragments;  ///< the fragments it is in, outermost first: `loop each line`, `[pair]`
  std::string result;                  ///< the name its result is bound to (`-> error`); "" when it binds none
  std::set<std::string> caught;        ///< the failures an attempt around it handles (DS-675)
  std::vector<Handed> handed;          ///< the declared functions it hands in as arguments (DS-691)
};

/// One way a behaviour ends, as its sequence writes it (DS-675): a return, or a fail, with the scenario it ends.
struct Return {
  std::string value;     ///< what it returns (`-1`, `error`); "" for a fail
  std::string fails;     ///< the failure it fails with (`LoadError`); "" for a return
  std::string scenario;  ///< the scenario or the condition of the innermost fragment it is in; "" outside any
};

/// What a subject's behaviours call (DS-674): read from the sequences whose subject it is, every scenario, in the order
/// they are written. A return is no call; a message whose callee the design does not declare is a call to what it
/// writes.
class Calls {
 public:
  explicit Calls(const model::Model& model) : model_(model) {}
  /// The one of `model`, made at the first question and kept by the model until it changes (DS-926): every diagram
  /// drawn from one model reads the same calls, walked once per subject.
  static const Calls& over(const model::Model& model);
  /// The behaviours of `subject`, the sequences that say what it does, in the order the model states them.
  std::vector<std::string> behaviours(const std::string& subject) const;
  /// The calls the behaviours of `subject` make, in the order written: walked once, then read in place (DS-926).
  const std::vector<Call>& of(const std::string& subject) const;
  /// What a call is drawn on: a function is its own box, a method or an operation its holder's.
  std::string boxOf(const Call& call) const;
  /// How the behaviours of `subject` end, in the order written: every return and every fail (DS-675).
  const std::vector<Return>& returns(const std::string& subject) const;

 private:
  /// The calls under one node of a sequence, a frame or a message, with the fragments around it.
  void walk(const std::string& node, std::vector<std::string>& fragments, const std::set<std::string>& parameters,
            const std::set<std::string>& caught, std::vector<Call>& out_calls, std::vector<Return>& out_returns) const;
  /// The declared function a name written as an argument in `scope` names: one of that scope first; "" for none.
  std::string functionNamed(const std::string& name, const std::string& scope) const;
  /// How a fragment reads around the calls in it: `loop <condition>`, `[<scenario or condition>]`, `[else]`.
  std::string fragmentOf(const model::Entity& frame) const;

  /// The declared functions by name, each (scope, identity) in the order the model states them: made at the first
  /// name asked for (DS-926).
  const std::map<std::string, std::vector<std::pair<std::string, std::string>>>& functions() const;

  const model::Model& model_;
  mutable std::map<std::string, std::vector<Call>> of_;         ///< of(), by subject, once asked (DS-926)
  mutable std::map<std::string, std::vector<Return>> returns_;  ///< returns(), by subject, once asked (DS-926)
  mutable std::map<std::string, std::vector<std::pair<std::string, std::string>>> functions_;
  mutable bool indexed_ = false;  ///< functions_ is made
};

}  // namespace query
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_QUERY_CALLS_HPP
