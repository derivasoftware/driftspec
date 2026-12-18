#include "drift/ds/bind/UseCaseBinder.hpp"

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

std::vector<std::string> UseCaseBinder::kinds() const { return {"usecase"}; }

void UseCaseBinder::bind(TSNode node, const BindContext& ctx) const {
  const std::string& scope = ctx.scope;
  const std::string& owner = ctx.owner;
  model::Entity e;
  e.kind = model::Kind::UseCase;
  e.name = ctx.reader.fieldText(node, Field::id);
  e.location = ctx.locationOf(node);
  e.id = ctx.artefact(e.name, e.location);  // in its spec (REQ-00907-1)
  e.scope = scope;
  const std::string operation = ctx.reader.fieldText(node, Field::name);
  if (!operation.empty()) {
    e.fields["operation"] = operation;
    signatures_.bind(node, ctx, e, scope, {});
  }
  fields_.bind(node, ctx, e);
  const drift::core::finding::Location at = e.location;
  const model::Entity& declared = ctx.declare(std::move(e));  // the model takes it, not a copy (DS-1286)
  if (!owner.empty()) ctx.relate({"about", declared.id, owner, at, ""});
  const std::string base = ctx.reader.fieldText(node, Field::base);
  // the use case it specialises is resolved like any artefact link: pinned, followed to its revision (DS-116)
  if (!base.empty())
    ctx.refer({declared.id, std::string(drift::core::text::trimWhitespace(base)), scope, "inherits", model::Kind::UseCase, at, "", {}});
  annotations_.bind(node, ctx, declared.id, scope);
  const uint32_t n = ts_node_named_child_count(node);
  for (uint32_t i = 0; i < n; ++i) {
    TSNode o = ts_node_named_child(node, i);
    if (!TreeReader::is(o, "outcome")) continue;
    model::Entity out;
    out.kind = model::Kind::Outcome;
    out.name = ctx.reader.fieldText(o, Field::name);
    out.id = declared.id + "::" + out.name;
    out.scope = declared.id;
    out.location = ctx.locationOf(o);
    out.fields["text"] = std::string(drift::core::text::trimWhitespace(ctx.reader.fieldText(o, Field::text)));
    const std::string returns = types_.bind(ctx.reader.child(o, Field::returns), ctx, scope, out.id, "uses", "", {}, out.location);
    if (!returns.empty()) out.fields["returns"] = returns;
    // the failure it is the end of: one escaping the scenario ends here, not as a failure undeclared (DS-467)
    const std::string fails = std::string(drift::core::text::trimWhitespace(ctx.reader.fieldText(o, Field::fails)));
    if (!fails.empty()) out.fields["fails"] = fails;
    const drift::core::finding::Location outAt = out.location;
    const std::string& outcome = ctx.declare(std::move(out)).id;
    ctx.relate({"contains", declared.id, outcome, outAt, ""});
  }
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
