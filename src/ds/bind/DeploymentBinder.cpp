#include "drift/ds/bind/DeploymentBinder.hpp"

#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/Field.hpp"

namespace drift {
namespace ds {
namespace bind {

using parse::Field;

std::vector<std::string> DeploymentBinder::kinds() const { return {"deployment"}; }

void DeploymentBinder::bind(TSNode node, const BindContext& ctx) const {
  const std::string& scope = ctx.scope;
  const std::string& owner = ctx.owner;
  model::Entity e;
  e.kind = model::Kind::Deployment;
  e.name = ctx.reader.fieldText(node, Field::name);
  e.id = model::Scope(scope).qualify(e.name).text();
  e.scope = scope;
  e.location = ctx.locationOf(node);
  fields_.bind(node, ctx, e);
  const model::Entity& declared = ctx.declare(std::move(e));
  if (!owner.empty()) ctx.relate({"contains", owner, declared.id, declared.location, ""});
  annotations_.bind(node, ctx, declared.id, declared.id);  // @contains: what it holds from elsewhere
  ctx.within(declared.id, declared.id).children(node);     // what it nests: modules and deployments
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
