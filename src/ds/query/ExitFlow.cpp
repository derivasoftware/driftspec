#include "drift/ds/query/ExitFlow.hpp"

#include <algorithm>

namespace drift {
namespace ds {
namespace query {

void ExitFlow::follow(const std::string& subject) {
  std::vector<std::string> order;
  reach(subject, order);
  for (bool again = true; again;) {
    again = false;
    for (const std::string& f : order) again = bringUp(f) || again;
  }
}

std::vector<Exit> ExitFlow::of(const std::string& subject) const {
  const auto at = exits_.find(subject);
  return at == exits_.end() ? std::vector<Exit>{} : at->second;
}

void ExitFlow::reach(const std::string& subject, std::vector<std::string>& out_order) {
  if (!followed_.insert(subject).second) return;
  std::vector<Call>& made = made_[subject];
  for (const Call& call : calls_.of(subject))
    if (!call.callee.empty() && call.through.empty()) made.push_back(call);  // a contract's are someone else's
  for (const Return& r : calls_.returns(subject))
    if (!r.value.empty()) returned_[subject].insert(r.value);
  exits_[subject] = starts(subject);
  const std::vector<Call> calls = made;
  for (const Call& call : calls) reach(call.callee, out_order);
  out_order.push_back(subject);
}

bool ExitFlow::bringUp(const std::string& subject) {
  bool brought = false;
  std::vector<Exit> all = exits_[subject];
  for (const Call& call : made_[subject]) {
    ++steps_;
    // an exit of a call bound to a name the function returns passes up through it
    const bool passesValue = !call.result.empty() && returned_[subject].count(call.result) > 0;
    for (const Exit& exit : exits_[call.callee]) {
      const bool passes = exit.fails.empty() ? passesValue : call.caught.count(exit.fails) == 0;
      const std::string origin = exit.origin.empty() ? call.callee : exit.origin;
      if (!passes || origin == subject) continue;  // its own, come back round a circle, it says already
      Exit up = exit;
      up.origin = origin;
      if (up.from.empty()) up.from = call.written;
      const bool said = std::any_of(all.begin(), all.end(), [&](const Exit& e) {
        return e.scenario == up.scenario && e.value == up.value && e.fails == up.fails && e.from == up.from;
      });  // one exit reaching it by two calls is said once
      if (said) continue;
      all.push_back(up);
      brought = true;
    }
  }
  exits_[subject] = std::move(all);
  return brought;
}

std::vector<Exit> ExitFlow::starts(const std::string& subject) const {
  std::vector<Exit> out;
  for (const Return& r : calls_.returns(subject)) {
    if (r.fails.empty() && r.scenario.empty()) continue;  // a plain return ends no scenario: it is the result
    Exit exit;
    exit.scenario = r.scenario;
    exit.value = r.value;
    exit.fails = r.fails;
    out.push_back(exit);
  }
  return out;
}

}  // namespace query
}  // namespace ds
}  // namespace drift
