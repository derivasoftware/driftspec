#include "drift/ds/bind/AnnotationBinder.hpp"

#include <algorithm>
#include <cstring>

#include "drift/core/text/Text.hpp"
#include "drift/ds/bind/TypeTokens.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/Field.hpp"

namespace drift {
namespace ds {
namespace bind {

using drift::core::parse::TreeReader;
using drift::core::text::join;
using parse::Field;

std::string AnnotationBinder::relationOf(model::Kind from, const model::AnnotationSpec& spec) {
  return from == model::Kind::Verification && !spec.onVerification.empty() ? spec.onVerification : spec.relation;
}

std::string AnnotationBinder::realiserRelation(const model::Metamodel& metamodel, const std::string& word, model::Kind writer) {
  const char* relation = writer == model::Kind::Requirement ? "satisfies" : writer == model::Kind::Constraint ? "constrained-by" : nullptr;
  const model::KindSpec* named = relation ? metamodel.specNamed(word) : nullptr;
  const model::RelationSpec* spec = named ? metamodel.relationOf(relation) : nullptr;
  if (!spec || metamodel.isArtefact(named->kind)) return "";  // @requirement, @verification keep their own meaning
  const bool starts = spec->from.empty() || std::find(spec->from.begin(), spec->from.end(), named->kind) != spec->from.end();
  return starts ? relation : "";
}

void AnnotationBinder::bind(TSNode node, const BindContext& ctx, const std::string& from, const std::string& scope) const {
  if (ts_node_is_null(node)) return;
  const model::Entity* entity = ctx.find(from);
  const uint32_t count = ts_node_named_child_count(node);
  for (uint32_t i = 0; i < count; ++i) {
    TSNode c = ts_node_named_child(node, i);
    if (!TreeReader::is(c, "annotation")) continue;
    const std::string kind = ctx.reader.fieldText(c, Field::kind);
    const std::string relation = entity ? realiserRelation(ctx.metamodel, kind, entity->kind) : "";
    if (!relation.empty()) {  // @class X in a requirement: X satisfies it, as @requirement in X says (REQ-00960-1)
      bind::Reference reference{
          from, ctx.reader.fieldText(c, Field::target), scope, relation, ctx.metamodel.specNamed(kind)->kind, ctx.locationOf(c), "", {}};
      reference.reversed = true;
      ctx.refer(std::move(reference));
      continue;
    }
    const model::AnnotationSpec& spec = ctx.metamodel.annotationOf(kind);
    if (spec.relation == "refers") {  // a word the language gives no meaning to: kept as a link, and said (DS-210)
      std::string known;
      for (const auto& a : ctx.metamodel.knownAnnotations()) known += (known.empty() ? "" : ", ") + a.name;
      ctx.report(ctx.metamodel.finding(
          model::Code::W_ANNOTATION_UNKNOWN,
          "@" + kind + " is no annotation the language knows (" + known + "); it is kept as a link nothing reads", ctx.locationOf(c)));
    }
    const std::string made = relationOf(entity ? entity->kind : model::Kind::Class, spec);
    // spec:ID, an artefact of another spec (REQ-00907-1): the spec's name is written before the target, with its colon
    const std::string target = ctx.reader.fieldText(c, Field::spec) + ctx.reader.fieldText(c, Field::target);
    ctx.refer({from, target, scope, made, spec.target, ctx.locationOf(c), "", {}});
  }
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
