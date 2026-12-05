#include "drift/ds/bind/FieldBinder.hpp"

#include <algorithm>
#include <cstring>

#include "drift/core/text/Text.hpp"
#include "drift/ds/bind/TypeTokens.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/Field.hpp"

namespace drift {
namespace ds {
namespace bind {

using drift::core::parse::TreeReader;
using drift::core::text::join;
using parse::Field;

bool FieldBinder::takesOne(model::FieldType type) {
  return type != model::FieldType::Names && type != model::FieldType::Patterns && type != model::FieldType::Records;
}

void FieldBinder::bind(TSNode node, const BindContext& ctx, model::Entity& out_entity) const {
  if (ts_node_is_null(node)) return;
  const uint32_t count = ts_node_named_child_count(node);
  for (uint32_t i = 0; i < count; ++i) {
    TSNode c = ts_node_named_child(node, i);
    if (TreeReader::is(c, "field")) {
      const std::string code = ctx.reader.fieldText(c, Field::code);
      const std::string key = ctx.reader.fieldText(c, Field::key) + (code.empty() ? "" : " " + code);
      const std::string value = std::string(drift::core::text::trimWhitespace(ctx.reader.fieldText(c, Field::value)));
      auto existing = out_entity.fields.find(key);
      if (existing == out_entity.fields.end() || existing->second.empty()) {
        out_entity.fields[key] = value;
        continue;
      }
      const model::FieldSpec* spec = ctx.metamodel.fieldOf(out_entity.kind, key);
      if (spec && takesOne(spec->type)) {  // a second title, status or kind: the first stands (DS-616, SIN-13, MET-02)
        ctx.report(ctx.metamodel.finding(model::Code::W_FIELD_REPEATED,
                                         ctx.metamodel.nameOf(out_entity.kind) + " " + model::Identity(out_entity.id).diagramName() +
                                             " writes " + key + ": twice; it takes one value, and keeps the first, " + existing->second,
                                         ctx.locationOf(c), out_entity.id));
        continue;
      }
      existing->second += ", " + value;  // a list accumulates (include: a / include: b)
    }
  }
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
