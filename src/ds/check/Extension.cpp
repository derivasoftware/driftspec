#include "drift/ds/check/Extension.hpp"

#include <algorithm>
#include <functional>
#include <stdexcept>

namespace drift {
namespace ds {
namespace check {

bool Extension::insert(const std::vector<const std::string*>& tuple) {
  if (order_.empty()) arity_ = tuple.size();
  if (tuple.size() != arity_) throw std::logic_error("a definition holds tuples of one size");
  if ((size() + 1) * 2 > table_.size()) grow();
  const std::size_t mask = table_.size() - 1;
  std::size_t slot = hash(tuple.data()) & mask;
  for (; table_[slot]; slot = (slot + 1) & mask)
    if (std::equal(tuple.begin(), tuple.end(), at(table_[slot] - 1))) return false;
  const auto row = static_cast<std::uint32_t>(size());
  flat_.insert(flat_.end(), tuple.begin(), tuple.end());
  order_.push_back(row);
  table_[slot] = row + 1;
  return true;
}

void Extension::grow() {
  std::vector<std::uint32_t> table(table_.empty() ? 64 : table_.size() * 2, 0);
  const std::size_t mask = table.size() - 1;
  for (std::uint32_t row = 0; row < size(); ++row) {
    std::size_t slot = hash(at(row)) & mask;
    while (table[slot]) slot = (slot + 1) & mask;
    table[slot] = row + 1;
  }
  table_ = std::move(table);
}

std::size_t Extension::hash(const std::string* const* tuple) const {
  // by place: it only says where a row is found again, never in what order rows are read. Places are evenly spaced, so
  // their low bits are alike: each step multiplies, and brings the high bits down to where the table looks
  std::uint64_t h = arity_;
  for (std::size_t i = 0; i < arity_; ++i) {
    h = (h ^ std::hash<const std::string*>()(tuple[i])) * 0x9E3779B97F4A7C15ull;
    h ^= h >> 32;
  }
  return static_cast<std::size_t>(h);
}

bool Extension::before(const std::string* a, const std::string* b) const {
  if (a == b) return false;
  const std::less<const std::string*> earlier;
  const std::string* first = names_.data();
  const std::string* last = first + names_.size();
  const auto kept = [&](const std::string* n) { return !earlier(n, first) && earlier(n, last); };
  return kept(a) && kept(b) ? earlier(a, b) : *a < *b;
}

bool Extension::rowBefore(std::uint32_t a, std::uint32_t b) const {
  const std::string* const* x = at(a);
  const std::string* const* y = at(b);
  for (std::size_t i = 0; i < arity_; ++i)
    if (x[i] != y[i]) return before(x[i], y[i]);
  return false;
}

void Extension::sort() const {
  if (sorted_ == order_.size()) return;
  const auto by = [this](std::uint32_t a, std::uint32_t b) { return rowBefore(a, b); };
  const auto fresh = order_.begin() + static_cast<std::ptrdiff_t>(sorted_);
  std::sort(fresh, order_.end(), by);
  std::inplace_merge(order_.begin(), fresh, order_.end(), by);
  sorted_ = order_.size();
}

const std::vector<std::uint32_t>& Extension::with(std::size_t position, const std::string* name) const {
  static const std::vector<std::uint32_t> kNone;
  if (byName_.size() < arity_) byName_.resize(arity_);
  ByName& index = byName_[position];
  for (; index.done < size(); ++index.done) {
    const auto row = static_cast<std::uint32_t>(index.done);
    index.rows[at(row)[position]].push_back(row);
  }
  const auto found = index.rows.find(name);
  return found == index.rows.end() ? kNone : found->second;
}

std::size_t Extension::lowerBound(const std::string& first) const {
  if (arity_ == 0) return 0;
  sort();
  const auto found = std::lower_bound(order_.begin(), order_.end(), &first,
                                      [this](std::uint32_t row, const std::string* f) { return before(at(row)[0], f); });
  return static_cast<std::size_t>(found - order_.begin());
}

}  // namespace check
}  // namespace ds
}  // namespace drift
