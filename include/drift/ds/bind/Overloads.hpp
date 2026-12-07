#ifndef DRIFTSPEC_BIND_OVERLOADS_HPP
#define DRIFTSPEC_BIND_OVERLOADS_HPP

#include <map>
#include <string>
#include <utility>

#include "drift/core/parse/TreeReader.hpp"

namespace drift {
namespace ds {
namespace bind {

/// What a holder writes more than once: each kind of node and name among its children, counted in one walk, so each
/// operation, method or function asks whether it is an overload without reading its siblings again (DS-455, DS-928).
class Overloads {
 public:
  /// The named children of `holder`, read once; a null holder writes none.
  Overloads(const drift::core::parse::TreeReader& reader, TSNode holder);
  /// Whether another child of the holder is a node of `node`'s kind with its name.
  bool of(const drift::core::parse::TreeReader& reader, TSNode node) const;

 private:
  std::map<std::pair<std::string, std::string>, int> written_;  // (kind of node, name) -> how many times
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif
