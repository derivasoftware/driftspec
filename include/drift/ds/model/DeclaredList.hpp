#ifndef DRIFTSPEC_MODEL_DECLAREDLIST_HPP
#define DRIFTSPEC_MODEL_DECLAREDLIST_HPP

#include <cstdint>
#include <vector>

namespace drift {
namespace ds {
namespace model {

/// The names a DeclaredNames lists under one key, by id: in the order of the names once read, until one more enters.
struct DeclaredList {
  std::vector<std::uint32_t> ids;
  bool sorted = true;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_DECLAREDLIST_HPP
