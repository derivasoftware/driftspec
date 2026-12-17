#ifndef DRIFTSPEC_MODEL_RELATIONRANGE_HPP
#define DRIFTSPEC_MODEL_RELATIONRANGE_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "drift/ds/model/Relation.hpp"
#include "drift/ds/model/RelationIterator.hpp"

namespace drift {
namespace ds {
namespace model {

/// Relations the index answers, read in place (DS-1258, CST-00030-1): the model's relations at a list of positions, in
/// the order stated, optionally only those of one kind. Walked with range-for, each one a `const Relation&` into the
/// model: no copy, no call through a std::function, and a loop may stop where it likes. Valid while the model is not
/// changed; whoever keeps a relation past that copies it. The kind it keeps to is its own copy, so a range made from a
/// literal stays sound through the loop that walks it; positions merged from several lists (ofKinds) are its own too.
class RelationRange {
 public:
  /// Nothing: what the index answers for a key it does not hold.
  RelationRange() = default;
  /// The relations at `positions`, which the model keeps; only those of `kind` when it is not empty.
  /// `moved`, when given, is the model's count of changes to its relations: a debug build checks it at every read.
  RelationRange(const std::vector<Relation>& relations, const std::vector<std::size_t>& positions, std::string kind = "",
                const std::size_t* moved = nullptr)
      : relations_(&relations),
        first_(positions.data()),
        last_(positions.data() + positions.size()),
        kind_(std::move(kind)),
        moved_(moved),
        seen_(moved ? *moved : 0) {}
  /// The relations on one key's chain through the model's index (DS-1256): from `first`, each next read from `next`.
  RelationRange(const std::vector<Relation>& relations, std::uint32_t first, const std::uint32_t* next, std::string kind = "",
                const std::size_t* moved = nullptr)
      : relations_(&relations), kind_(std::move(kind)), moved_(moved), seen_(moved ? *moved : 0), chainFirst_(first), chainNext_(next) {}
  /// The relations at positions this range keeps itself: several lists merged into the order stated.
  RelationRange(const std::vector<Relation>& relations, std::vector<std::size_t>&& owned, const std::size_t* moved = nullptr)
      : relations_(&relations),
        owned_(std::move(owned)),
        first_(owned_.data()),
        last_(owned_.data() + owned_.size()),
        moved_(moved),
        seen_(moved ? *moved : 0) {}
  // Its positions may be its own: moved, they go with it (a vector's buffer moves); copied, they would point at the
  // copied-from range's.
  RelationRange(RelationRange&& other) noexcept
      : relations_(other.relations_),
        owned_(std::move(other.owned_)),
        first_(other.first_),
        last_(other.last_),
        kind_(std::move(other.kind_)),
        moved_(other.moved_),
        seen_(other.seen_),
        chainFirst_(other.chainFirst_),
        chainNext_(other.chainNext_) {}
  RelationRange(const RelationRange&) = delete;
  RelationRange& operator=(const RelationRange&) = delete;
  RelationRange& operator=(RelationRange&&) = delete;

  RelationIterator begin() const {
    if (chainNext_) return RelationIterator(relations_, chainFirst_, chainNext_, &kind_, moved_, seen_);
    return RelationIterator(relations_, first_, last_, &kind_, moved_, seen_);
  }
  RelationIterator end() const {
    if (chainNext_) return RelationIterator(relations_, kChainEnd, chainNext_, &kind_, moved_, seen_);
    return RelationIterator(relations_, last_, last_, &kind_, moved_, seen_);
  }
  /// Whether it holds no relation (of its kind, when it keeps to one).
  bool empty() const { return begin() == end(); }

 private:
  const std::vector<Relation>* relations_ = nullptr;
  std::vector<std::size_t> owned_;
  const std::size_t* first_ = nullptr;
  const std::size_t* last_ = nullptr;
  std::string kind_;
  const std::size_t* moved_ = nullptr;
  std::size_t seen_ = 0;
  static constexpr std::uint32_t kChainEnd = 0xFFFFFFFFu;
  std::uint32_t chainFirst_ = kChainEnd;      ///< a chain's first position
  const std::uint32_t* chainNext_ = nullptr;  ///< a chain's next of each position; none for a list of positions
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_RELATIONRANGE_HPP
