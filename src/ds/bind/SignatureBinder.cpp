#include "drift/ds/bind/SignatureBinder.hpp"

#include <algorithm>
#include <cctype>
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

std::string SignatureBinder::normalised(std::string_view type) {
  std::string written;
  for (const char c : drift::core::text::trimWhitespace(type)) {  // a run of whitespace is one space
    const bool space = c == ' ' || c == '\t' || c == '\n' || c == '\r';
    if (space && (written.empty() || written.back() == ' ')) continue;
    written += space ? ' ' : c;
  }
  return written;
}

std::string SignatureBinder::identityOf(const drift::core::parse::TreeReader& reader, TSNode node, const std::string& bare,
                                        const Overloads& overloads) {
  if (!overloads.of(reader, node)) return bare;
  std::vector<std::string> types;
  for (uint32_t i = 0; i < ts_node_named_child_count(node); ++i) {
    const TSNode parameters = ts_node_named_child(node, i);
    if (!TreeReader::is(parameters, "parameters")) continue;
    for (uint32_t j = 0; j < ts_node_named_child_count(parameters); ++j) {
      const TSNode type = reader.child(ts_node_named_child(parameters, j), Field::type);
      types.push_back(ts_node_is_null(type) ? "" : normalised(reader.textOf(type)));
    }
  }
  return model::Identity(bare).withParameters(join(types, ", ")).text();
}

void SignatureBinder::bind(TSNode node, const BindContext& ctx, model::Entity& out_entity, const std::string& scope,
                           const std::vector<std::string>& params) const {
  TSNode parameters{};
  for (uint32_t i = 0; i < ts_node_named_child_count(node); ++i) {
    if (TreeReader::is(ts_node_named_child(node, i), "parameters")) parameters = ts_node_named_child(node, i);
  }
  std::vector<std::string> paramTexts;
  if (!ts_node_is_null(parameters)) {
    const uint32_t n = ts_node_named_child_count(parameters);
    for (uint32_t i = 0; i < n; ++i) {
      TSNode p = ts_node_named_child(parameters, i);
      // the parameter's head as written, its default apart: what it takes is name: type, what it may be left as is
      // the default (DS-333)
      std::string head(ctx.reader.textOf(p));
      const TSNode given = ctx.reader.child(p, Field::default_);
      if (!ts_node_is_null(given)) {
        head = head.substr(0, ts_node_start_byte(given) - ts_node_start_byte(p));
        while (!head.empty() && (head.back() == '=' || std::isspace(static_cast<unsigned char>(head.back())))) head.pop_back();
      }
      paramTexts.push_back(std::string(drift::core::text::trimWhitespace(head)));
      TSNode type = ctx.reader.child(p, Field::type);
      out_entity.params.push_back({ctx.reader.fieldText(p, Field::name),
                                   ts_node_is_null(type) ? "" : std::string(drift::core::text::trimWhitespace(ctx.reader.textOf(type))),
                                   ctx.reader.fieldText(p, Field::default_)});
      types_.bind(ctx.reader.child(p, Field::type), ctx, scope, out_entity.id, "uses", "", params, ctx.locationOf(p));
    }
  }
  out_entity.fields["params"] = join(paramTexts, ", ");  // parameters and returns give use (R16)
  const std::string returns =
      types_.bind(ctx.reader.child(node, Field::returns), ctx, scope, out_entity.id, "uses", "", params, ctx.locationOf(node));
  if (!returns.empty()) out_entity.fields["returns"] = returns;
  // every name the types write, declared or not, for a rule's has(m.types, "dict") where the kind keeps it (DS-1142)
  if (ctx.metamodel.fieldOf(out_entity.kind, "types")) {
    std::vector<std::string> named;
    for (const model::Param& p : out_entity.params) TypeBinder::names(p.type, params, named);
    TypeBinder::names(returns, params, named);
    if (!named.empty()) out_entity.fields["types"] = join(named, ", ");
  }
  TSNode fails = ctx.reader.child(node, Field::fails);  // what it promises it may fail with; `fails nothing` promises none (DS-189)
  if (!ts_node_is_null(fails)) {
    std::vector<std::string> names;
    for (uint32_t i = 0; i < ts_node_named_child_count(fails); ++i)
      names.push_back(std::string(drift::core::text::trimWhitespace(ctx.reader.textOf(ts_node_named_child(fails, i)))));
    out_entity.fields["fails"] = join(names, ", ");
  }
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
