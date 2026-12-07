#ifndef DRIFTSPEC_QUERY_CALLERS_HPP
#define DRIFTSPEC_QUERY_CALLERS_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/ds/model/Model.hpp"
#include "drift/ds/query/Calls.hpp"

namespace drift {
namespace ds {
namespace query {

/// One call into a function (DS-677): who makes it, and the call as its sequence writes it.
struct CallSite {
  std::string caller;  ///< the function or method whose behaviour makes the call
  Call call;
  std::string handedBy;  ///< for a function handed in as an argument: the caller that hands it in, the only way up
                         ///< from `caller` on this site's stacks; "" for a call written to it
};

/// One way to reach a function (DS-677), as a debugger's backtrace: frames[0] the function asked about, each next frame
/// its caller, the last an entry point (or where the path turned back on itself); sites[i] where frames[i+1]'s call to
/// frames[i] sits.
struct Stack {
  std::vector<std::string> frames;
  std::vector<std::string> sites;
  bool recursion = false;  ///< the last frame calls one already in the stack: the stack ends there
};

/// Every way to reach a function (DS-677): the calls of the whole design read once and turned around, callee to its
/// call sites. An entry point is a public function or method of the design that nothing in it calls.
class Callers {
 public:
  explicit Callers(const model::Model& model);
  /// The one of `model`, made at the first question and kept by the model until it changes (DS-926): every callers
  /// diagram drawn from one model reads the same calls, turned around once.
  static const Callers& over(const model::Model& model);
  /// The call sites into `callee`, in the order the model states the callers.
  const std::vector<CallSite>& of(const std::string& callee) const;
  /// Whether a stack starts at `function`: it is public and nothing in the design calls it.
  bool entry(const std::string& function) const;
  /// Every distinct way to reach `target`, one stack per sequence of call sites, at most `limit`; `more` says how many
  /// were left out.
  std::vector<Stack> stacks(const std::string& target, std::size_t limit, std::size_t& more) const;

 private:
  void climb(Stack stack, const std::string& only, std::size_t limit, std::vector<Stack>& out, std::size_t& more) const;

  const model::Model& model_;
  std::map<std::string, std::vector<CallSite>> into_;
  const std::vector<CallSite> none_;
};

}  // namespace query
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_QUERY_CALLERS_HPP
