#ifndef DRIFTSPEC_CHECK_DISTINCTANSWERS_HPP
#define DRIFTSPEC_CHECK_DISTINCTANSWERS_HPP

#include <set>
#include <string>
#include <utility>
#include <vector>

namespace drift {
namespace ds {
namespace check {

/// What a solve has answered already, told apart by some slots of a binding (DS-768): a binding whose slots were
/// answered has nothing new to give, however the others end.
class DistinctAnswers {
 public:
  explicit DistinctAnswers(std::vector<int> slots) : slots_(std::move(slots)) {}
  /// Whether every one of the slots is bound: what is left to find can only end in one answer.
  bool bound(const std::vector<const std::string*>& bindings) const {
    for (const int slot : slots_)
      if (!bindings[static_cast<std::size_t>(slot)]) return false;
    return true;
  }
  /// Whether every one of the slots is bound, and an answer with these has been kept.
  bool answered(const std::vector<const std::string*>& bindings) const {
    if (kept_.empty() || !bound(bindings)) return false;
    key(bindings);
    return kept_.count(key_) > 0;
  }
  /// Keeps an answer; whether it is the first with its slots.
  bool keep(const std::vector<const std::string*>& bindings) {
    key(bindings);
    return kept_.insert(key_).second;
  }

 private:
  /// The slots' texts into key_.
  void key(const std::vector<const std::string*>& bindings) const {
    key_.clear();
    for (const int slot : slots_) key_.push_back(bindings[static_cast<std::size_t>(slot)]);
  }

  std::vector<int> slots_;
  std::set<std::vector<const std::string*>> kept_;  ///< by place: one text in two places only misses a saving
  mutable std::vector<const std::string*> key_;     ///< one buffer, kept between asks
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_DISTINCTANSWERS_HPP
