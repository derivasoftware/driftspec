#include "drift/ds/bind/EnumBinder.hpp"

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

std::vector<std::string> EnumBinder::kinds() const { return {"enum"}; }

void EnumBinder::bind(TSNode node, const BindContext& ctx) const {
  const std::string& scope = ctx.scope;
  const std::string& owner = ctx.owner;
  const drift::core::finding::Location loc = ctx.locationOf(node);
  model::Entity e;
  e.kind = model::Kind::Enum;
  e.name = ctx.reader.fieldText(node, Field::name);
  if (ctx.reader.fieldText(node, Field::visibility) == "-") e.fields["visibility"] = "-";
  e.id = model::Scope(scope).qualify(e.name).text();
  e.scope = scope;
  e.location = loc;
  std::vector<std::string> values;
  const uint32_t n = ts_node_named_child_count(node);
  for (uint32_t j = 0; j < n; ++j) {
    TSNode v = ts_node_named_child(node, j);
    if (TreeReader::is(v, "enum_value")) values.push_back(std::string(drift::core::text::trimWhitespace(ctx.reader.textOf(v))));
  }
  e.fields["values"] = join(values, ", ");
  fields_.bind(node, ctx, e);                                 // a note, as any entity's body opens with fields (REQ-00032-2)
  const model::Entity& declared = ctx.declare(std::move(e));  // the model takes it, not a copy (DS-1286)
  if (!owner.empty()) ctx.relate({"contains", owner, declared.id, loc, ""});
  annotations_.bind(node, ctx, declared.id, scope);  // an enum realises requirements like a class
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
