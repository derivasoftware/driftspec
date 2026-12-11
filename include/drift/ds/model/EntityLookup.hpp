#ifndef DRIFTSPEC_MODEL_ENTITYLOOKUP_HPP
#define DRIFTSPEC_MODEL_ENTITYLOOKUP_HPP

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>

namespace drift {
namespace ds {
namespace model {

struct Entity;

/// What the model keeps by identity, found in constant time (DS-703): a hash of views of the map's own keys to its
/// entities, never a copy of either. The map stays the model's one store and its order is every reader's order; this
/// only answers "which entity has this identity". Built at the first question about a map, kept in step as entities
/// enter, dropped when identities move (rename); a question about another map (the model was copied or moved) builds
/// it again, so its views never outlive what they point into.
class EntityLookup {
 public:
  EntityLookup() = default;
  /// A lookup copied or moved is not built: its views are of the map it was built from, and the map it now serves is
  /// another, or the same one holding other entities, at the same address (DS-1116). The next find builds it.
  EntityLookup(const EntityLookup&) {}
  EntityLookup(EntityLookup&&) noexcept {}
  EntityLookup& operator=(const EntityLookup&) {
    forget();
    return *this;
  }
  EntityLookup& operator=(EntityLookup&&) noexcept {
    forget();
    return *this;
  }
  ~EntityLookup() = default;
  /// The entity `entities` keeps under `id`, or nullptr.
  Entity* find(std::map<std::string, Entity>& entities, std::string_view id);
  /// The entity that just entered `entities`, under its key.
  void entered(const std::map<std::string, Entity>& entities, const std::string& key, Entity& entity);
  /// Every view dropped: the identities of the map moved.
  void forget();

 private:
  std::unordered_map<std::string_view, Entity*> byId_;  ///< views of the map's keys, to its entities
  std::uintptr_t source_ = 0;                           ///< the address of the map byId_ was built from, a tag never followed; 0: not built
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_ENTITYLOOKUP_HPP
