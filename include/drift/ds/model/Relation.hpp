#ifndef DRIFTSPEC_MODEL_RELATION_HPP
#define DRIFTSPEC_MODEL_RELATION_HPP

#include <string>

#include "drift/core/finding/Location.hpp"

namespace drift {
namespace ds {
namespace model {

/// A typed relation between two identities.
struct Relation {
  std::string kind;  ///< contains, refines, verifies, realises, inherits, uses, owns, refs, shares, instantiates, ...
  std::string from;
  std::string to;
  drift::core::finding::Location location;
  std::string multiplicity;  ///< for owns/refs/shares: "1", "0..1" or "*" (R16); empty otherwise
  /// a contains written with @contains (DS-894 C1, DS-950): the container holds a box whose home is elsewhere. It is
  /// the same contains to every reader; the tree alone tells it from a home, so a box has one parent there (I2)
  bool capture = false;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_RELATION_HPP
