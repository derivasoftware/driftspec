#include "drift/ds/bind/FieldBinder.hpp"

#include <algorithm>
#include <cstring>
#include <string_view>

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

std::string FieldBinder::artefactsNamed(const std::string& patterns, const BindContext& ctx, const drift::core::finding::Location& at) {
  std::vector<std::string> kept;
  bool changed = false;
  for (const std::string& pattern : drift::core::text::splitTrimmed(patterns, ',')) {
    const std::string named = model::ArtefactName::matches(pattern) ? ctx.artefact(pattern, at) : pattern;
    if (named.empty() || ctx.specs().namesUnread(pattern))
      ctx.referUnread(model::Specs::specIn(pattern));  // listed by ds query specs (REQ-00910-1)
    changed = changed || named != pattern;
    if (!named.empty()) kept.push_back(named);  // one of a spec not read selects nothing (REQ-00908-1)
  }
  return changed ? join(kept, ", ") : patterns;  // as written when no artefact is renamed
}

model::FieldPlace FieldBinder::placeOf(TSNode field, const std::string& key, const BindContext& ctx) {
  drift::core::finding::Location whole = ctx.locationOf(field);
  const TSNode node = ctx.reader.child(field, Field::value);
  if (ts_node_is_null(node)) return {key, whole, {whole.file, whole.endLine, whole.endColumn, whole.endLine, whole.endColumn}};
  // the node takes the spaces around the value, which the value the entity carries does not
  const std::string text = ctx.reader.textOf(node);
  const std::string_view kept = drift::core::text::trimWhitespace(text);
  drift::core::finding::Location value = ctx.locationOf(node);
  const auto past = [&](std::string_view passed) {
    for (const char c : passed) {
      if (c == '\n') ++value.line;
      value.column = c == '\n' ? 1 : value.column + 1;
    }
  };
  past(std::string_view(text).substr(0, static_cast<std::size_t>(kept.data() - text.data())));
  const int line = value.line;
  const int column = value.column;
  past(kept);
  value.endLine = whole.endLine = value.line;
  value.endColumn = whole.endColumn = value.column;
  value.line = line;
  value.column = column;
  return {key, whole, value};
}

void FieldBinder::bind(TSNode node, const BindContext& ctx, model::Entity& out_entity) const {
  if (ts_node_is_null(node)) return;
  const uint32_t count = ts_node_named_child_count(node);
  for (uint32_t i = 0; i < count; ++i) {
    TSNode c = ts_node_named_child(node, i);
    if (TreeReader::is(c, "field")) {
      const std::string code = ctx.reader.fieldText(c, Field::code);
      const std::string key = ctx.reader.fieldText(c, Field::key) + (code.empty() ? "" : " " + code);
      out_entity.written.push_back(placeOf(c, key, ctx));
      const model::FieldSpec* spec = ctx.metamodel.fieldOf(out_entity.kind, key);
      std::string value = std::string(drift::core::text::trimWhitespace(ctx.reader.fieldText(c, Field::value)));
      if (spec && spec->type == model::FieldType::Patterns) value = artefactsNamed(value, ctx, ctx.locationOf(c));
      auto existing = out_entity.fields.find(key);
      if (existing == out_entity.fields.end() || existing->second.empty()) {
        out_entity.fields[key] = value;
        continue;
      }
      if (spec && takesOne(spec->type)) {  // a second title, status or kind: the first stands (DS-616)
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
