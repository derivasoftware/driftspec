#ifndef DRIFTSPEC_CHECK_EXTENSION_HPP
#define DRIFTSPEC_CHECK_EXTENSION_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "drift/ds/check/ByName.hpp"

namespace drift {
namespace ds {
namespace check {

/// What a definition holds for (DS-770): its tuples in one flat array of names the facts keep, each tuple once, found
/// again by a table of rows and listed in the order of the names. A name is told by its place, so the caller gives each
/// text at the one place the facts keep it. It makes no block per tuple and copies no name. A row stays good until the
/// next insert; the facts refuse to grow while a solve reads them.
class Extension {
 public:
  /// Over the facts' names, sorted: two of them sort as their places do; any other name sorts by its text.
  explicit Extension(const std::vector<std::string>& names) : names_(names) {}
  Extension(const Extension&) = delete;

  /// Keeps a tuple; whether it is new. Every tuple has as many names as the first.
  bool insert(const std::vector<const std::string*>& tuple);
  std::size_t size() const { return order_.size(); }
  /// How many names a tuple has; 0 before the first.
  std::size_t arity() const { return arity_; }
  /// The names of the k-th tuple, in the order of the names.
  const std::string* const* row(std::size_t k) const {
    sort();
    return at(order_[k]);
  }
  /// The names of the k-th tuple, in the order they were inserted.
  const std::string* const* inserted(std::size_t k) const { return at(static_cast<std::uint32_t>(k)); }
  /// The tuples whose name at `position` is kept at `name`, as places in the order of insertion; made on the first ask and
  /// brought up to date on each (REQ-00756-1).
  const std::vector<std::uint32_t>& with(std::size_t position, const std::string* name) const;
  /// The first tuple, in the order of the names, whose first name is not before `first`.
  std::size_t lowerBound(const std::string& first) const;

 private:
  const std::string* const* at(std::uint32_t row) const { return flat_.data() + static_cast<std::size_t>(row) * arity_; }
  /// Whether a name sorts before another.
  bool before(const std::string* a, const std::string* b) const;
  bool rowBefore(std::uint32_t a, std::uint32_t b) const;
  std::size_t hash(const std::string* const* tuple) const;
  void grow();
  /// Sorts the rows that came since the last read, and merges them in.
  void sort() const;

  const std::vector<std::string>& names_;
  std::size_t arity_ = 0;
  std::vector<const std::string*> flat_;      ///< each tuple's names, one after another, in the order inserted
  std::vector<std::uint32_t> table_;          ///< row + 1 by hash, 0 for empty; its length a power of two
  mutable std::vector<std::uint32_t> order_;  ///< the rows; the first sorted_ of them in the order of the names
  mutable std::size_t sorted_ = 0;
  mutable std::vector<ByName> byName_;  ///< by position: each name's tuples
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_EXTENSION_HPP
