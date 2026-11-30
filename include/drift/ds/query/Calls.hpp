#ifndef DRIFTSPEC_QUERY_CALLS_HPP
#define DRIFTSPEC_QUERY_CALLS_HPP

#include <set>
#include <string>
#include <vector>

#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace query {

/// One call a behaviour makes, as its sequence writes it (DS-674).
struct Call {
  std::string message;                 ///< the message's identity
  std::string callee;                  ///< what it calls, when the design declares it: a function, a method, an operation
  std::string through;                 ///< the parameter it is made through (`handler`); "" for a direct call
  std::string written;                 ///< what it calls as written: `fopen`, `handler.call`
  std::vector<std::string> fragments;  ///< the fragments it is in, outermost first: `loop each line`, `[pair]`
};

/// What a subject's behaviours call (DS-674): read from the sequences whose subject it is, every scenario, in the order
/// they are written. A return is no call; a message whose callee the design does not declare is a call to what it
/// writes.
class Calls {
 public:
  explicit Calls(const model::Model& model) : model_(model) {}
  /// The behaviours of `subject`, the sequences that say what it does, in the order the model states them.
  std::vector<std::string> behaviours(const std::string& subject) const;
  /// The calls the behaviours of `subject` make, in the order written.
  std::vector<Call> of(const std::string& subject) const;
  /// What a call is drawn on: a function is its own box, a method or an operation its holder's.
  std::string boxOf(const Call& call) const;

 private:
  /// The calls under one node of a sequence, a frame or a message, with the fragments around it.
  void walk(const std::string& node, std::vector<std::string>& fragments, const std::set<std::string>& parameters,
            std::vector<Call>& out) const;
  /// How a fragment reads around the calls in it: `loop <condition>`, `[<scenario or condition>]`, `[else]`.
  std::string fragmentOf(const model::Entity& frame) const;

  const model::Model& model_;
};

}  // namespace query
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_QUERY_CALLS_HPP
