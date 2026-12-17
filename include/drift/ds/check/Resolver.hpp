#ifndef DRIFTSPEC_CHECK_RESOLVER_HPP
#define DRIFTSPEC_CHECK_RESOLVER_HPP

#include <string>
#include <unordered_map>
#include <vector>

#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/NameForm.hpp"

namespace drift {
namespace ds {
namespace check {

/// Read-only questions about a model: what a name means where it is written (R5, R10), what a
/// type inherits and holds, what is private on a way down (DS-125). The checker and the evaluator of
/// rules ask it; neither needs the other to know what a name is.
class Resolver {
 public:
  explicit Resolver(const model::Model& model) : model_(model) {}

  /// Resolve `name` as written in `scope`: innermost scope first, then outward, then global; a bare name
  /// found nowhere on the way is the one class of that name in the same package (DS-18).
  /// Returns the identity, or "" when nothing declares it, or when two classes of the package share the name.
  std::string resolve(const std::string& name, const std::string& scope) const;
  /// resolve() with the name's form read already: the same answer, the name not scanned again (DS-734).
  std::string resolve(const std::string& name, const std::string& scope, const model::NameForm& form) const;
  /// The classes a bare name could be when it resolves to nothing because two or more classes of its package
  /// share it, by identity; empty when it resolves, when nothing is of that name, or when it is not bare (DS-325).
  std::vector<std::string> ambiguous(const std::string& name, const std::string& scope) const;
  /// ambiguous() for a caller that resolved `name` already: `resolved` is what resolve() answered, and nothing in the
  /// model changed since, so the name is not resolved a second time.
  std::vector<std::string> ambiguous(const std::string& name, const std::string& scope, const std::string& resolved) const;
  /// ambiguous() with the name's form read already (DS-734).
  std::vector<std::string> ambiguous(const std::string& name, const std::string& scope, const std::string& resolved,
                                     const model::NameForm& form) const;
  /// Whether `derived` is `base` or inherits from it, transitively.
  bool derives(const std::string& derived, const std::string& base) const;
  /// The member `name` of a type: its own, else the nearest one it inherits; nullptr when none declares it.
  /// `argc`, when a call gives it, narrows the overloads of `name` to those it could be a call of (DS-455); one left is
  /// the member, two or more none (overloadsOf says which).
  const model::Entity* member(const std::string& type, const std::string& name, int argc = -1) const;
  /// The overloads of `name` in `type` or, failing that, its nearest base that has any (DS-455): the operations whose
  /// identity is `name(...)`, those taking `argc` parameters when a call gives it. A call matches what it could call.
  std::vector<std::string> overloadsOf(const std::string& type, const std::string& name, int argc = -1) const;
  /// The overloads of the function `name` as written in `scope`, resolved outward like any name: those of the nearest
  /// scope that declares any of that name, taking `argc` parameters when a call gives it (DS-580). `owner` gets that
  /// scope, also when none takes `argc`; it stays empty when no scope declares an overload of the name.
  std::vector<std::string> functionOverloads(const std::string& name, const std::string& scope, int argc, std::string* owner) const;
  /// The element of a type written as the code writes it: the one entity of the design its text names
  /// (`list[Scope]`, `std::map<std::string, Scope*>` → the class Scope); "" for none or for two (DS-18).
  std::string resolveTypeText(const std::string& text, const std::string& scope) const;
  /// What is private on the way from `from` down to `target`; empty when everything crossed is public.
  std::string privateOnTheWay(const std::string& from, const std::string& target) const;

 private:
  /// The one class or enum named `name` (with its arity, Box<1>) in the package of `scope`; "" for none or two.
  std::string inPackage(const std::string& name, const std::string& scope) const;
  /// Every class or enum named `name` (with its arity) in the package of `scope`, by identity.
  std::vector<std::string> namesakes(const std::string& name, const std::string& scope) const;

  const model::Model& model_;
  /// A scope's levels, innermost first, as outer() walks them: a function of the scope's text alone, so kept for the
  /// resolver's life whatever the model declares meanwhile (DS-733, REQ-00381-1).
  const std::vector<std::string>& levelsOf(const std::string& scope) const;
  /// Whether `level` qualifies `name` into an identity the model keeps, the candidate written into one buffer.
  bool keepsQualified(const std::string& level, const std::string& name) const;
  mutable std::unordered_map<std::string, std::vector<std::string>> levels_;
  mutable std::string candidate_;  ///< the last candidate keepsQualified wrote
  // buffers that keep their room between calls, so a lookup builds no string of its own (DS-1229)
  mutable std::string package_;             ///< the package namesakes asks
  mutable std::string simple_;              ///< the name namesakes asks, without its arity
  mutable std::string member_;              ///< the member member and overloadsOf look for at one level
  mutable std::string walk_;                ///< the scope privateOnTheWay walks
  mutable std::vector<std::size_t> chain_;  ///< the lengths of the scopes out of privateOnTheWay's start
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_RESOLVER_HPP
