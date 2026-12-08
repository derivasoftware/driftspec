#include "drift/ds/model/DeclaredNames.hpp"

#include <algorithm>
#include <charconv>
#include <string_view>

#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace model {

namespace {

/// The number after a declared name's last dash: REQ-00001-10 → 10 (0 when none is written there).
unsigned long long revisionNumber(std::string_view name) {
  const std::size_t dash = name.rfind('-');
  unsigned long long n = 0;
  if (dash != std::string_view::npos) std::from_chars(name.data() + dash + 1, name.data() + name.size(), n);
  return n;
}

}  // namespace

void DeclaredNames::add(DeclaredList& list, std::uint32_t id) {
  list.ids.push_back(id);
  list.sorted = list.ids.size() == 1;
}

void DeclaredNames::drop(DeclaredList& list, std::uint32_t id) {
  list.ids.erase(std::remove(list.ids.begin(), list.ids.end(), id), list.ids.end());  // what stays keeps its order
}

void DeclaredNames::enter(const Entity& entity) {
  const std::uint32_t id = names_.intern(entity.id);
  add(members_[names_.intern(entity.scope)], id);
  if (!entity.expected) enterDeclared(id, entity);
}

void DeclaredNames::replace(const Entity& kept, const Entity& entity) {
  if (kept.expected && !entity.expected && kept.scope == entity.scope) {
    enterDeclared(names_.intern(entity.id), entity);
    return;
  }
  leave(kept);
  enter(entity);
}

void DeclaredNames::enterDeclared(std::uint32_t id, const Entity& entity) {
  add(revisions_[names_.intern(ArtefactName::stemOf(entity.id))], id);
  // a bare name the resolver finds by package needs no pass over the model (DS-336)
  if (entity.kind == Kind::Class || entity.kind == Kind::Enum)
    add(named_[pair(names_.intern(Scope::packageOf(entity.scope)), names_.intern(entity.name))], id);
}

void DeclaredNames::leave(const Entity& entity) {
  const std::uint32_t id = names_.find(entity.id);
  if (const auto m = members_.find(names_.find(entity.scope)); m != members_.end()) drop(m->second, id);
  if (entity.expected) return;
  if (const auto r = revisions_.find(names_.find(ArtefactName::stemOf(entity.id))); r != revisions_.end()) drop(r->second, id);
  if (entity.kind == Kind::Class || entity.kind == Kind::Enum) {
    const auto n = named_.find(pair(names_.find(Scope::packageOf(entity.scope)), names_.find(entity.name)));
    if (n != named_.end()) drop(n->second, id);
  }
}

void DeclaredNames::sort(DeclaredList& list) const {
  if (list.sorted) return;
  std::sort(list.ids.begin(), list.ids.end(), [this](std::uint32_t a, std::uint32_t b) { return names_.view(a) < names_.view(b); });
  list.sorted = true;
}

std::vector<std::string> DeclaredNames::read(DeclaredList& list) const {
  sort(list);
  std::vector<std::string> out;
  out.reserve(list.ids.size());
  for (const std::uint32_t id : list.ids) out.emplace_back(names_.view(id));
  return out;
}

std::vector<std::string> DeclaredNames::members(std::string_view scope) const {
  const auto found = members_.find(names_.find(scope));
  return found == members_.end() ? std::vector<std::string>{} : read(found->second);
}

std::string DeclaredNames::revisionOf(const std::string& artefact) const {
  const auto found = revisions_.find(names_.find(ArtefactName::stemOf(artefact)));
  if (found == revisions_.end() || found->second.ids.empty()) return "";
  // the highest revision, by its number: REQ-00001-10 after REQ-00001-9, as driftdomain reads it (DS-972); the same
  // number written twice (-9, -09) by text
  const auto higher = [this](std::uint32_t a, std::uint32_t b) {
    const std::string_view x = names_.view(a), y = names_.view(b);
    const unsigned long long nx = revisionNumber(x), ny = revisionNumber(y);
    return nx != ny ? nx < ny : x < y;
  };
  const auto& ids = found->second.ids;
  return std::string(names_.view(*std::max_element(ids.begin(), ids.end(), higher)));
}

std::vector<std::string> DeclaredNames::named(std::string_view package, std::string_view name) const {
  const auto found = named_.find(pair(names_.find(package), names_.find(name)));
  return found == named_.end() ? std::vector<std::string>{} : read(found->second);
}

}  // namespace model
}  // namespace ds
}  // namespace drift
