#include "drift/ds/model/Derived.hpp"

namespace drift {
namespace ds {
namespace model {

Derived& Derived::operator=(const Derived&) {
  forget();  // what was derived from the model assigned to is not of this one
  return *this;
}

Derived& Derived::operator=(Derived&&) noexcept {
  forget();
  return *this;
}

std::shared_ptr<const void> Derived::find(const std::string& key) const {
  const auto at = kept_.find(key);
  return at == kept_.end() ? nullptr : at->second;
}

void Derived::keep(const std::string& key, std::shared_ptr<const void> value) { kept_[key] = std::move(value); }

void Derived::forget() { kept_.clear(); }

}  // namespace model
}  // namespace ds
}  // namespace drift
