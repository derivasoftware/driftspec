#ifndef DRIFTSPEC_MODEL_RELATIONITERATOR_HPP
#define DRIFTSPEC_MODEL_RELATIONITERATOR_HPP

#include <cstddef>
#include <iterator>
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

  RelationIterator(const std::vector<Relation>* relations, const std::size_t* at, const std::size_t* end, const std::string* kind)
      : relations_(relations), at_(at), end_(end), kind_(kind) {
    skip();
  }
  reference operator*() const { return (*relations_)[*at_]; }
  pointer operator->() const { return &(*relations_)[*at_]; }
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
    while (at_ != end_ && (*relations_)[*at_].kind != *kind_) ++at_;
  }
  const std::vector<Relation>* relations_;
  const std::size_t* at_;
  const std::size_t* end_;
  const std::string* kind_;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_RELATIONITERATOR_HPP
