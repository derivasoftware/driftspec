#ifndef DRIFTSPEC_CHECK_DISTINCTANSWERS_HPP
#define DRIFTSPEC_CHECK_DISTINCTANSWERS_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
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
    if (rows_ == 0 || !bound(bindings)) return false;
    return table_[probe(bindings)] != 0;
  }
  /// Keeps an answer; whether it is the first with its slots.
  bool keep(const std::vector<const std::string*>& bindings) {
    if ((rows_ + 1) * 2 > table_.size()) grow();
    const std::size_t at = probe(bindings);
    if (table_[at] != 0) return false;
    for (const int slot : slots_) kept_.push_back(bindings[static_cast<std::size_t>(slot)]);
    table_[at] = static_cast<std::uint32_t>(++rows_);
    return true;
  }
  /// How many answers are kept.
  std::size_t size() const { return rows_; }
  /// The slots of the k-th answer kept, in the order of the slots: the answers are read where they are kept, never
  /// copied (DS-885).
  const std::string* const* row(std::size_t k) const { return kept_.data() + k * slots_.size(); }

 private:
  /// One more text of a key into its hash: places are evenly spaced, so each step multiplies and brings the high bits
  /// down to where the table looks (as Extension does).
  static std::uint64_t mix(std::uint64_t h, const std::string* text) {
    h = (h ^ std::hash<const std::string*>()(text)) * 0x9E3779B97F4A7C15ull;
    return h ^ (h >> 32);
  }
  /// Where the binding's slots are kept, or the empty place they would take.
  std::size_t probe(const std::vector<const std::string*>& bindings) const {
    std::uint64_t h = slots_.size();
    for (const int slot : slots_) h = mix(h, bindings[static_cast<std::size_t>(slot)]);
    const std::size_t mask = table_.size() - 1;
    std::size_t at = static_cast<std::size_t>(h) & mask;
    for (; table_[at]; at = (at + 1) & mask) {
      const std::string* const* kept = kept_.data() + (table_[at] - 1) * slots_.size();
      bool same = true;
      for (std::size_t i = 0; i < slots_.size() && same; ++i) same = kept[i] == bindings[static_cast<std::size_t>(slots_[i])];
      if (same) break;
    }
    return at;
  }
  /// Twice the places, every kept answer placed again.
  void grow() {
    std::vector<std::uint32_t> table(table_.empty() ? 64 : table_.size() * 2, 0);
    const std::size_t mask = table.size() - 1;
    for (std::size_t row = 0; row < rows_; ++row) {
      std::uint64_t h = slots_.size();
      for (std::size_t i = 0; i < slots_.size(); ++i) h = mix(h, kept_[row * slots_.size() + i]);
      std::size_t at = static_cast<std::size_t>(h) & mask;
      while (table[at]) at = (at + 1) & mask;
      table[at] = static_cast<std::uint32_t>(row + 1);
    }
    table_ = std::move(table);
  }
  std::vector<int> slots_;
  std::vector<const std::string*> kept_;  ///< each kept answer's slots, one after another: no block per answer (DS-885)
  std::vector<std::uint32_t> table_;      ///< row + 1 by hash, 0 for empty; its length a power of two
  std::size_t rows_ = 0;                  ///< how many answers are kept
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_DISTINCTANSWERS_HPP
