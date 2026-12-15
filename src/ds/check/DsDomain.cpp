#include "drift/ds/check/DsDomain.hpp"

#include <algorithm>
#include <set>

namespace drift {
namespace ds {
namespace check {

DsDomain::DsDomain(const model::Metamodel& metamodel, const Facts& facts) : metamodel_(metamodel), facts_(facts) {
  std::set<std::string> names;
  for (const auto& kind : metamodel_.kinds())
    for (const auto& f : kind.fields)
      if (f.name.find('*') == std::string::npos) names.insert(f.name);  // a family (local.*) is no one name
  fields_.assign(names.begin(), names.end());
}

bool DsDomain::isKind(const std::string& name) const { return metamodel_.specNamed(name) != nullptr; }

bool DsDomain::isConstantKind(const std::string& kind) const {
  const model::KindSpec* spec = metamodel_.specNamed(kind);
  return spec && metamodel_.isArtefact(spec->kind);
}

bool DsDomain::isNamespaceKind(const std::string& kind) const {
  const model::KindSpec* spec = metamodel_.specNamed(kind);
  return spec && spec->kind == model::Kind::Package;
}

bool DsDomain::isRelation(const std::string& name) const { return metamodel_.relationOf(name) != nullptr; }

bool DsDomain::joins(const std::string& relation, const std::string& kind, bool from) const {
  const model::RelationSpec* spec = metamodel_.relationOf(relation);
  const model::KindSpec* k = metamodel_.specNamed(kind);
  if (!spec || !k) return true;  // the language says nothing
  if (!spec->pairs.empty()) {
    for (const auto& p : spec->pairs)
      if ((from ? p.first : p.second) == k->kind) return true;
    return false;
  }
  const auto& ends = from ? spec->from : spec->to;
  return ends.empty() || std::find(ends.begin(), ends.end(), k->kind) != ends.end();
}

bool DsDomain::declares(const std::string& field) const {
  for (const auto& kind : metamodel_.kinds())
    if (metamodel_.fieldOf(kind.kind, field)) return true;
  return false;
}

bool DsDomain::isList(const std::string& field) const {
  for (const auto& kind : metamodel_.kinds())
    if (const model::FieldSpec* spec = metamodel_.fieldOf(kind.kind, field))
      if (spec->type == model::FieldType::Names) return true;
  return false;
}

const std::vector<std::string>* DsDomain::values(const std::string& field) const {
  const auto cached = closed_.find(field);
  if (cached != closed_.end()) return cached->second.empty() ? nullptr : &cached->second;
  bool declared = false;
  bool closed = true;  // every kind that declares the field closes it
  std::set<std::string> values;
  for (const auto& kind : metamodel_.kinds())
    if (const model::FieldSpec* spec = metamodel_.fieldOf(kind.kind, field)) {
      declared = true;
      closed = closed && !spec->values.empty() && spec->type != model::FieldType::Names;
      values.insert(spec->values.begin(), spec->values.end());
    }
  std::vector<std::string>& out = closed_[field];  // empty when open or undeclared: a closed field holds a value
  if (declared && closed) out.assign(values.begin(), values.end());
  return out.empty() ? nullptr : &out;
}

}  // namespace check
}  // namespace ds
}  // namespace drift
