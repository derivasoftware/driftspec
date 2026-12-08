#ifndef DRIFTSPEC_MODEL_DECLAREDNAMES_HPP
#define DRIFTSPEC_MODEL_DECLAREDNAMES_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "drift/core/memory/Strings.hpp"
#include "drift/ds/model/DeclaredList.hpp"

namespace drift {
namespace ds {
namespace model {

struct Entity;

/// What each scope declares, the declared revisions of each artefact, and the classes and enums of each package by
/// simple name, on ids of names kept once (CST-00730-1): one table for the three, so an identity is stored once, and
/// its stem and its package are read in place, never built as strings. Every answer is in the order of the names.
class DeclaredNames {
 public:
  /// An entity enters, or leaves as it entered: an expected one is a member of its scope and nothing else.
  void enter(const Entity& entity);
  void leave(const Entity& entity);
  /// An entity takes the place of the one kept under its identity. One only expected in the same scope keeps its place
  /// among the members, so declaring what was expected looks for nothing in the scope's list.
  void replace(const Entity& kept, const Entity& entity);
  /// The identities declared in `scope`, expected ones included, by name.
  std::vector<std::string> members(std::string_view scope) const;
  /// The greatest declared identity of an artefact, written with any revision or with none; "" for none.
  std::string revisionOf(const std::string& artefact) const;
  /// The declared classes and enums named `name` in `package`, by identity.
  std::vector<std::string> named(std::string_view package, std::string_view name) const;
  /// How many names it keeps, each once (CST-00730-1).
  std::size_t kept() const { return names_.size(); }

 private:
  static std::uint64_t pair(std::uint32_t package, std::uint32_t name) { return (static_cast<std::uint64_t>(package) << 32) | name; }
  /// What a declared entity answers besides being a member of its scope.
  void enterDeclared(std::uint32_t id, const Entity& entity);
  static void add(DeclaredList& list, std::uint32_t id);
  static void drop(DeclaredList& list, std::uint32_t id);
  /// The number after a declared name's last dash, 0 when none is written there (DS-972).
  static unsigned long long revisionNumber(std::string_view name);
  /// Puts a list in the order of its names, once until one more enters.
  void sort(DeclaredList& list) const;
  std::vector<std::string> read(DeclaredList& list) const;
  drift::core::memory::Strings names_;
  // mutable: a const question puts its list in order, so one thread at a time asks a model (CST-00732-1)
  mutable std::unordered_map<std::uint32_t, DeclaredList> members_;    ///< by scope
  mutable std::unordered_map<std::uint32_t, DeclaredList> revisions_;  ///< by stem
  mutable std::unordered_map<std::uint64_t, DeclaredList> named_;      ///< by package and simple name
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_DECLAREDNAMES_HPP
