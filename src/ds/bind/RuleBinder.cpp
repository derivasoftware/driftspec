#include "drift/ds/bind/RuleBinder.hpp"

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

std::vector<std::string> RuleBinder::kinds() const { return {"rule", "definition"}; }

void RuleBinder::bind(TSNode node, const BindContext& ctx) const {
  const std::string& scope = ctx.scope;
  const std::string& owner = ctx.owner;
  const drift::core::finding::Location loc = ctx.locationOf(node);
  model::Entity e;
  e.kind = TreeReader::is(node, "rule") ? model::Kind::Rule : model::Kind::Definition;
  e.name = ctx.reader.fieldText(node, Field::name);
  const model::Entity* in = owner.empty() ? nullptr : ctx.find(owner);
  // a rule of a class or a member is named under it: p@m::Order::priced, p@m::Link::send::in-range
  const bool inClass = in && (in->kind == model::Kind::Class || in->kind == model::Kind::Method || in->kind == model::Kind::Function ||
                              in->kind == model::Kind::Operator || in->kind == model::Kind::Attribute);  // DS-224
  e.id = inClass ? owner + "::" + e.name : model::Scope(scope).qualify(e.name).text();
  e.scope = inClass ? owner : scope;
  e.location = loc;
  fields_.bind(node, ctx, e);
  formulas_.bind(node, ctx, e);
  const model::Entity& declared = ctx.declare(std::move(e));  // the model takes it, not a copy (DS-1286)
  if (!owner.empty()) ctx.relate({"contains", owner, declared.id, loc, ""});
  annotations_.bind(node, ctx, declared.id, scope);
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
