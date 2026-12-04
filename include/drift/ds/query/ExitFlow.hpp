#ifndef DRIFTSPEC_QUERY_EXITFLOW_HPP
#define DRIFTSPEC_QUERY_EXITFLOW_HPP

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/query/Calls.hpp"
#include "drift/ds/query/Exit.hpp"

namespace drift {
namespace ds {
namespace query {

/// How each function can end (DS-835): the exits that start in it and the ones that pass up through it from the calls it
/// makes. Each function is worked out from its calls, again until no exit is new, so functions that call each other in a
/// circle cost rounds over their calls and no walk of their paths.
class ExitFlow {
 public:
  explicit ExitFlow(const Calls& calls) : calls_(calls) {}
  /// Works out `subject` and all it reaches.
  void follow(const std::string& subject);
  /// The exits of a function followed, the ones that start in it first; none for any other.
  std::vector<Exit> of(const std::string& subject) const;
  /// How many calls were looked at, to say what it cost.
  std::size_t steps() const { return steps_; }

 private:
  /// The functions `subject` reaches, each after what it calls.
  void reach(const std::string& subject, std::vector<std::string>& out_order);
  /// Brings up into `subject` the exits of its calls; whether one was new.
  bool bringUp(const std::string& subject);
  /// The exits that start in the behaviours of `subject`: a return or a fail that ends a scenario, and every fail.
  std::vector<Exit> starts(const std::string& subject) const;

  const Calls& calls_;
  std::set<std::string> followed_;
  std::map<std::string, std::vector<Call>> made_;          // by function, the calls it makes
  std::map<std::string, std::set<std::string>> returned_;  // by function, the names its behaviours return
  std::map<std::string, std::vector<Exit>> exits_;
  std::size_t steps_ = 0;
};

}  // namespace query
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_QUERY_EXITFLOW_HPP
