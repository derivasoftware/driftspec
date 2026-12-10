#include "drift/ds/export/FactsExport.hpp"

#include <algorithm>
#include <string_view>
#include <tuple>

#include "drift/core/facts/Containment.hpp"
#include "drift/core/facts/Frame.hpp"
#include "drift/core/text/Text.hpp"

namespace drift {
namespace ds {
namespace exporter {

using drift::core::facts::Containment;
using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;
using drift::core::facts::Perspective;

drift::core::facts::Perspective FactsExport::perspective(model::Category category) {
  switch (category) {
    case model::Category::Behaviour:
      return Perspective::Dynamic;
    case model::Category::Logic:
      return Perspective::Logic;
    case model::Category::View:
      return Perspective::View;
    default:  // structure and artefacts: what the design is made of and what it answers to
      return Perspective::Static;
  }
}

drift::core::facts::FieldClass FactsExport::classOf(model::Kind kind, const std::string& key) const {
  const model::FieldSpec* spec = metamodel_.fieldOf(kind, key);
  if (spec == nullptr) return FieldClass::Semantic;  // one the binder sets that no kind declares (a message's argc)
  if (spec->source == model::FieldSource::Derived) return FieldClass::Derived;
  return spec->type == model::FieldType::Text ? FieldClass::Prose : FieldClass::Semantic;
}

std::string FactsExport::place(const drift::core::finding::Location& location) {
  if (location.file.empty()) return "";
  return location.file + ":" + std::to_string(location.line) + ":" + std::to_string(location.column);
}

void FactsExport::declare(FactBase& out_facts) const {
  for (const model::KindSpec& k : metamodel_.kinds()) {
    const std::string& kind = metamodel_.nameOf(k.kind);
    out_facts.kind(kind, perspective(k.category), k.ordered ? Containment::Ordered : Containment::Keyed);
    out_facts.field(kind, "@name", FieldClass::Semantic);
    out_facts.field(kind, "@flags", FieldClass::Semantic);
    out_facts.field(kind, "@expected", FieldClass::Semantic);
    out_facts.field(kind, "@location", FieldClass::Cosmetic);
    for (const model::FieldSpec& f : k.fields) {
      if (f.name.empty() || f.name.back() == '*') continue;  // a family: declared with each key it matches, as met
      out_facts.field(kind, f.name, classOf(k.kind, f.name));
    }
  }
  for (const model::RelationSpec& r : metamodel_.relations()) out_facts.relationKind(r.kind, r.derived);
}

void FactsExport::fill(const model::Model& model, const std::vector<std::string>& roots, FactBase& out_facts) const {
  declare(out_facts);
  // the order written, so an ordered kind's children come in it: by file and place, what was never written last
  std::vector<const model::Entity*> entities;
  for (const auto& pair : model.entities()) entities.push_back(&pair.second);
  std::stable_sort(entities.begin(), entities.end(), [](const model::Entity* a, const model::Entity* b) {
    // compared in place: a tuple of copies would copy each file name on every comparison
    const bool aNowhere = a->location.file.empty(), bNowhere = b->location.file.empty();
    return std::tie(aNowhere, a->location.file, a->location.line, a->location.column) <
           std::tie(bNowhere, b->location.file, b->location.line, b->location.column);
  });
  for (const model::Entity* e : entities) {
    const std::string& kind = metamodel_.nameOf(e->kind);
    // by rows: the entity's and its kind's once, each field's by name within its kind, no key looked up again
    const std::uint32_t row = out_facts.entity(e->id, kind, e->scope);
    const std::uint32_t kindRow = out_facts.kindOf(row);
    const auto put = [&](std::string_view field, std::string_view text) { out_facts.value(row, out_facts.fieldOf(kindRow, field), text); };
    put("@name", e->name);
    if (!e->flags.empty()) put("@flags", drift::core::text::join(e->flags, ","));
    if (e->expected) put("@expected", "true");
    const std::string at = place(e->location);
    if (!at.empty()) put("@location", at);
    for (const auto& [key, value] : e->fields) {
      std::uint32_t field = out_facts.fieldOf(kindRow, key);
      if (field == FactBase::none())
        field = out_facts.field(kind, key, classOf(e->kind, key));  // one the binder sets that the metamodel does not declare
      out_facts.value(row, field, value);
    }
  }
  for (const model::Relation& r : model.index().all()) {
    if (out_facts.relationKindNamed(r.kind) == FactBase::none()) out_facts.relationKind(r.kind, false);
    out_facts.relation(r.kind, r.from, r.to, r.multiplicity);
  }
  for (const auto* list : {&model.findings(), &model.coverage()}) {
    for (const drift::core::finding::Finding& f : *list) {
      std::vector<std::string_view> bound;
      if (!f.subject.empty()) bound.push_back(f.subject);
      out_facts.finding(f.code, metamodel_.severityOf(f.severity).name, f.subject, bound, f.message, place(f.location));
    }
  }
  out_facts.frame(drift::core::facts::Frame{"driftspec", metamodel_.version(), "",
                                            roots});  // the revision is the caller's: ds reads files, not a history
  out_facts.seal();
}

}  // namespace exporter
}  // namespace ds
}  // namespace drift
