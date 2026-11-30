#ifndef DRIFTSPEC_QUERY_CALLTREE_HPP
#define DRIFTSPEC_QUERY_CALLTREE_HPP

#include <string>
#include <vector>

#include "drift/ds/model/Model.hpp"
#include "drift/ds/query/Calls.hpp"

namespace drift {
namespace ds {
namespace query {

/// One way out of a call (DS-675): a return or a fail that ends a scenario, where it starts, as it reaches a caller.
struct Exit {
  std::string scenario;  ///< the scenario it ends, or the condition it is under
  std::string value;     ///< what it returns; "" for a fail
  std::string fails;     ///< the failure; "" for a return
  std::string from;      ///< the function it starts in; "" when it starts in the call itself
};

/// One call of a call tree (DS-675): what it calls as written and, when the design declares it, what that is; the
/// calls it makes in turn, in the order written; the exits that start in it and the ones that pass up through it.
struct CallNode {
  std::string id;                  ///< `<what it calls>|<path>`: a viewer lights every call of a function by the
                                   ///< identity before the bar (DS-675); the path keeps it unique per call site
  std::string path;                ///< the message identities from the root, joined by `/`
  std::string callee;              ///< the function, method or operation called; "" when the design declares none
  std::string written;             ///< what is called, as written (`fopen`, `handler.call`); the root's name for the root
  std::string through;             ///< the parameter it is made through; "" for a direct call
  std::string label;               ///< where the call sits in its caller: the loops and the innermost named branch
  bool recursion = false;          ///< it calls back a function already on the path: the path ends here
  std::vector<std::string> loops;  ///< the loops its calls sit in, each once, as written (`each line the reader gives`)
  std::vector<Exit> exits;
  std::vector<CallNode> children;
};

/// A behaviour's call chain (DS-675): from a function, the calls its sequences write, then the calls of each callee
/// the design declares, as many levels as asked. An exit starts where a scenario returns or fails; it passes up
/// through a caller that returns the name the call's result is bound to, and a fail through any caller whose attempt
/// does not handle it; it stops at the first caller that does neither.
class CallTree {
 public:
  explicit CallTree(const model::Model& model) : model_(model), calls_(model) {}
  /// The tree of `subject`, `levels` levels of calls below it.
  CallNode of(const std::string& subject, int levels) const;
  /// Where a call sits, as the tree says it: ⟳ when it is in a loop (the caller's box says which), and the innermost
  /// branch that is not a bare else.
  static std::string labelOf(const std::vector<std::string>& fragments);

 private:
  /// One node, its children grown while levels remain; `path` holds the functions above it.
  CallNode grow(CallNode node, std::vector<std::string>& path, int levels) const;
  /// The exits that start in the behaviours of `subject`: a return or a fail that ends a scenario, and every fail.
  std::vector<Exit> starts(const std::string& subject) const;

  const model::Model& model_;
  const Calls calls_;
};

}  // namespace query
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_QUERY_CALLTREE_HPP
