#include "drift/ds/bind/MemberBodyBinder.hpp"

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

void MemberBodyBinder::bind(TSNode member, const BindContext& ctx, model::Entity& out_entity, const std::string& scope) const {
  fields_.bind(member, ctx, out_entity);
  TSNode body = ctx.reader.child(member, Field::body);
  if (!ts_node_is_null(body)) fields_.bind(body, ctx, out_entity);
  const model::Entity* declared = ctx.find(out_entity.id);
  // only the declaration the model kept takes the fields: a duplicate is reported and leaves the first as it was
  const drift::core::finding::Location& at = declared ? declared->location : out_entity.location;
  if (declared && at.file == out_entity.location.file && at.line == out_entity.location.line && at.column == out_entity.location.column) {
    ctx.place(out_entity.id, out_entity.written);
    for (const auto& f : out_entity.fields) ctx.annotate(out_entity.id, f.first, f.second);
  }
  if (ts_node_is_null(body)) return;
  annotations_.bind(body, ctx, out_entity.id, scope);
  ctx.within(scope, out_entity.id).children(body);  // nested requirements and constraints are about the member
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
