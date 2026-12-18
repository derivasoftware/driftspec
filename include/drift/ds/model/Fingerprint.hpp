#ifndef DRIFTSPEC_MODEL_FINGERPRINT_HPP
#define DRIFTSPEC_MODEL_FINGERPRINT_HPP

#include <cstddef>
#include <string>

#include "drift/core/finding/Location.hpp"

namespace drift {
namespace ds {
namespace model {

/// Values mixed one after another into one number (DS-1255): the same values in the same order give the same number;
/// another value, or the same ones in another order, another number but for an accidental 64-bit collision.
class Fingerprint {
 public:
  explicit Fingerprint(std::size_t seed = 0) : hash_(seed) {}
  /// One value more, after the ones before it.
  void add(std::size_t value);
  /// A text, as its hash.
  void addText(const std::string& text);
  /// A place: its file, then its line, column, end line and end column.
  void addPlace(const drift::core::finding::Location& at);
  /// The number, from every value added.
  std::size_t value() const { return hash_; }

 private:
  std::size_t hash_;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_FINGERPRINT_HPP
