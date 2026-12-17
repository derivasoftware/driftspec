#ifndef DRIFTSPEC_MODEL_RELATIONITERATOR_HPP
#define DRIFTSPEC_MODEL_RELATIONITERATOR_HPP

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "drift/ds/model/Relation.hpp"

namespace drift {
namespace ds {
namespace model {

/// One step through a RelationRange (DS-1258): the model's relation at a position, skipping those not of the range's kind
/// when it keeps to one. A view into the model, as the range is. It walks either a list of positions or one key's chain
/// through the model's index (DS-1256): each position's next of the same key, until none.
class RelationIterator {
 public:
  using iterator_category = std::forward_iterator_tag;
  using value_type = Relation;
  using difference_type = std::ptrdiff_t;
  using pointer = const Relation*;
  using reference = const Relation&;

  RelationIterator(const std::vector<Relation>* relations, const std::size_t* at, const std::size_t* end, const std::string* kind,
                   const std::size_t* moved = nullptr, std::size_t seen = 0)
      : relations_(relations), at_(at), end_(end), kind_(kind), moved_(moved), seen_(seen) {
    skip();
  }
  /// Along a chain: from `first`, each next position read from `next`, until kEnd.
  RelationIterator(const std::vector<Relation>* relations, std::uint32_t first, const std::uint32_t* next, const std::string* kind,
                   const std::size_t* moved = nullptr, std::size_t seen = 0)
      : relations_(relations), kind_(kind), moved_(moved), seen_(seen), position_(first), next_(next) {
    skip();
  }
  const Relation& operator*() const {
    checked();
    return (*relations_)[here()];
  }
  RelationIterator& operator++() {
    step();
    skip();
    return *this;
  }
  bool operator==(const RelationIterator& other) const { return at_ == other.at_ && position_ == other.position_; }
  bool operator!=(const RelationIterator& other) const { return !(*this == other); }

 private:
  static constexpr std::uint32_t kEnd = 0xFFFFFFFFu;
  bool done() const { return next_ ? position_ == kEnd : at_ == end_; }
  std::size_t here() const { return next_ ? position_ : *at_; }
  void step() {
    if (next_)
      position_ = next_[position_];
    else
      ++at_;
  }
  void skip() {
    if (kind_->empty()) return;
    while (!done()) {
      checked();  // the kind is read from the relation too
      if ((*relations_)[here()].kind == *kind_) return;
      step();
    }
  }
  // Every read of a relation comes through here. A debug build refuses it when the model changed its relations since
  // the range was made: a defect of ds, not of the specification read, as relate's own refusal is (DS-1258,
  // CST-00030-1).
  void checked() const {
#ifndef NDEBUG
    if (moved_ && *moved_ != seen_) throw std::logic_error("a relation read in place after the model changed its relations");
#endif
  }
  const std::vector<Relation>* relations_;
  const std::size_t* at_ = nullptr;
  const std::size_t* end_ = nullptr;
  const std::string* kind_;
  const std::size_t* moved_;             ///< the model's count of changes to its relations, when the range was given one
  std::size_t seen_;                     ///< that count when the range was made
  std::uint32_t position_ = kEnd;        ///< where it stands on a chain
  const std::uint32_t* next_ = nullptr;  ///< the chain's next of each position; none for a list of positions
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_RELATIONITERATOR_HPP
