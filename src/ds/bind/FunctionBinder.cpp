#include "drift/ds/bind/FunctionBinder.hpp"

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

std::vector<std::string> FunctionBinder::kinds() const { return {"function"}; }

void FunctionBinder::bind(TSNode node, const BindContext& ctx) const {
  const std::string& scope = ctx.scope;
  const std::string& owner = ctx.owner;
  model::Entity e;
  e.kind = model::Kind::Function;
  e.name = ctx.reader.fieldText(node, Field::name);
  // ds@ds::load: a function is named like a class of its module; an overload carries its types (DS-455)
  e.id = SignatureBinder::identityOf(ctx.reader, node, model::Scope(scope).qualify(e.name).text(),
                                     Overloads(ctx.reader, ts_node_parent(node)));
  e.scope = scope;
  e.location = ctx.locationOf(node);
  const std::string visibility = ctx.reader.fieldText(node, Field::visibility);
  e.fields["visibility"] = visibility.empty() ? "+" : visibility;
  const std::vector<std::string> own =
      TypeBinder::params(ctx.reader, ctx.reader.child(node, Field::params));  // a templated function (DS-18)
  if (!own.empty()) e.fields["template"] = join(own, ", ");
  signatures_.bind(node, ctx, e, scope, own);
  ctx.declare(e);
  if (!owner.empty()) ctx.relate({"contains", owner, e.id, e.location, ""});
  bodies_.bind(node, ctx, e, scope);  // annotations, rules and nested artefacts, as a method's
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
