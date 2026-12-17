#ifndef DRIFTSPEC_MODEL_RELATIONCHAINS_HPP
#define DRIFTSPEC_MODEL_RELATIONCHAINS_HPP

#include <cstdint>
#include <vector>

namespace drift {
namespace ds {
namespace model {

/// The relations of each key, one list per key threaded through the relations' positions (DS-1256): a key's first and
/// last position, and each position's next of the same key. A relation is linked when the model relates it, with no
/// list of its own to allocate; positions arrive in ascending order, so each key's list is in the order stated. The
/// keys are the model's interned names (Indexed::names): an identity a relation leaves or reaches, or its kind.
class RelationChains {
 public:
  static constexpr std::uint32_t kEnd = 0xFFFFFFFFu;  ///< no position: past a key's last, or a key with none

  /// `position` joins the list of `key`, after every position linked before it.
  void link(std::uint32_t key, std::uint32_t position);
  /// The first position of `key`, or kEnd for a key with none.
  std::uint32_t first(std::uint32_t key) const { return key < head_.size() ? head_[key] : kEnd; }
  /// The position after `position` in its key's list, or kEnd.
  std::uint32_t after(std::uint32_t position) const { return next_[position]; }
  /// Every position's next, for an iterator that walks a list without the chains.
  const std::uint32_t* next() const { return next_.data(); }
  /// No lists: the model links every position again in its new order.
  void clear();

 private:
  std::vector<std::uint32_t> head_;  ///< each key's first position
  std::vector<std::uint32_t> tail_;  ///< each key's last, where the next joins
  std::vector<std::uint32_t> next_;  ///< each position's next of the same key
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_RELATIONCHAINS_HPP
