#ifndef DRIFTSPEC_MODEL_DERIVED_HPP
#define DRIFTSPEC_MODEL_DERIVED_HPP

#include <map>
#include <memory>
#include <string>

namespace drift {
namespace ds {
namespace model {

/// What readers work out from the whole model and ask for again, each under its own key (DS-926): the model keeps it
/// and reads none of it. It refers to the model it was worked out from, at that model's address, so a copy or a move
/// of the model starts with none, and every entity or relation change of the model drops it.
class Derived {
 public:
  Derived() = default;
  Derived(const Derived&) {}
  Derived(Derived&&) noexcept {}
  Derived& operator=(const Derived&);
  Derived& operator=(Derived&&) noexcept;
  /// What is kept under `key`; null when nothing is.
  std::shared_ptr<const void> find(const std::string& key) const;
  /// Keep `value` under `key`, in place of what was.
  void keep(const std::string& key, std::shared_ptr<const void> value);
  /// Drop everything kept: an entity or a relation of the model changed.
  void forget();

 private:
  std::map<std::string, std::shared_ptr<const void>> kept_;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_DERIVED_HPP
