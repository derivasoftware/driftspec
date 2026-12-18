#include "drift/ds/model/Fingerprint.hpp"

#include <functional>

namespace drift {
namespace ds {
namespace model {

void Fingerprint::add(std::size_t value) { hash_ ^= value + 0x9e3779b97f4a7c15ULL + (hash_ << 6) + (hash_ >> 2); }

void Fingerprint::addText(const std::string& text) { add(std::hash<std::string>{}(text)); }

void Fingerprint::addPlace(const drift::core::finding::Location& at) {
  addText(at.file);
  for (const int n : {at.line, at.column, at.endLine, at.endColumn}) add(static_cast<std::size_t>(n));
}

}  // namespace model
}  // namespace ds
}  // namespace drift
