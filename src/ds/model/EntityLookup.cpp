#include "drift/ds/model/EntityLookup.hpp"

#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace model {

Entity* EntityLookup::find(std::map<std::string, Entity>& entities, std::string_view id) {
  const auto asked = reinterpret_cast<std::uintptr_t>(&entities);
  if (source_ != asked) {  // never built, dropped, or built from another model's map
    byId_.clear();
    byId_.reserve(entities.size());
    for (auto& pair : entities) byId_.emplace(std::string_view(pair.first), &pair.second);
    source_ = asked;
  }
  const auto it = byId_.find(id);
  return it == byId_.end() ? nullptr : it->second;
}

void EntityLookup::entered(const std::map<std::string, Entity>& entities, const std::string& key, Entity& entity) {
  if (source_ == reinterpret_cast<std::uintptr_t>(&entities))
    byId_.emplace(std::string_view(key), &entity);  // else the next find builds it whole
}

void EntityLookup::forget() {
  byId_.clear();
  source_ = 0;
}

EntityLookup::EntityLookup(const EntityLookup& /*other*/) {}

EntityLookup& EntityLookup::operator=(const EntityLookup& /*other*/) {
  forget();
  return *this;
}

}  // namespace model
}  // namespace ds
}  // namespace drift
