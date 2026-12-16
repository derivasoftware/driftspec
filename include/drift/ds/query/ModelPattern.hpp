#ifndef DRIFTSPEC_QUERY_MODELPATTERN_HPP
#define DRIFTSPEC_QUERY_MODELPATTERN_HPP

#include <string>
#include <vector>

#include "drift/core/query/Pattern.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace query {

/// One pattern of a diagram's include or exclude, read once (DS-212, DS-385) by the core's query::Pattern (DS-1202
/// slice 2): an identity; a prefix with * over the identity or the scope (`p@m::*` is the module p@m and everything in
/// it); a module named as such; or a template written without its arity. ds tells the core how it writes identities
/// (`::` and `<`) and whether the text names a module of the model, and finds what the pattern may take through the
/// model's own indexes.
class ModelPattern {
 public:
  /// `text` read against `model`, which says whether it names a module.
  ModelPattern(const model::Model& model, std::string text);
  /// Whether `entity` falls under the pattern.
  bool takes(const model::Entity& entity) const { return pattern_.takes(entity.id, entity.scope); }
  /// What it may take, found through the model's indexes, not a pass over it (DS-931): every entity it takes is
  /// among them, some more than once, and some it does not take; ask takes() of each.
  std::vector<const model::Entity*> candidates(const model::Model& model) const;

 private:
  drift::core::query::Pattern pattern_;  ///< the core's reading of what is written
};

}  // namespace query
}  // namespace ds
}  // namespace drift

#endif
