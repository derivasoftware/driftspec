#ifndef DRIFTSPEC_MODEL_RELATIONITERATOR_HPP
#define DRIFTSPEC_MODEL_RELATIONITERATOR_HPP

#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "drift/ds/model/Relation.hpp"

namespace drift {
namespace ds {
namespace model {

/// One step through a RelationRange (DS-1258): the model's relation at a position, skipping those not of the range's kind
/// when it keeps to one. A view into the model, as the range is.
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
  const Relation& operator*() const {
    checked();
    return (*relations_)[*at_];
  }
  RelationIterator& operator++() {
    ++at_;
    skip();
    return *this;
  }
  bool operator==(const RelationIterator& other) const { return at_ == other.at_; }
  bool operator!=(const RelationIterator& other) const { return at_ != other.at_; }

 private:
  void skip() {
    if (kind_->empty()) return;
    while (at_ != end_) {
      checked();  // the kind is read from the relation too
      if ((*relations_)[*at_].kind == *kind_) return;
      ++at_;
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
  const std::size_t* at_;
  const std::size_t* end_;
  const std::string* kind_;
  const std::size_t* moved_;  ///< the model's count of changes to its relations, when the range was given one
  std::size_t seen_;          ///< that count when the range was made
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_RELATIONITERATOR_HPP
