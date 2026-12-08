#include "drift/ds/bind/VariableBinder.hpp"

#include "drift/ds/bind/Overloads.hpp"

namespace drift {
namespace ds {
namespace bind {

std::vector<std::string> VariableBinder::kinds() const { return {"attribute"}; }

void VariableBinder::bind(TSNode node, const BindContext& ctx) const {
  // a class binds its own attributes; one met here is the module's, written where its functions are (DS-26)
  const model::Entity* module = ctx.find(ctx.owner);
  if (!module || module->kind != model::Kind::Module) return;  // a class's own attribute: its ClassBinder binds it
  // in the class's place, the module's names are where its types resolve, as a class's members resolve in its module
  model::Entity holder = *module;
  holder.scope = module->id;
  members_.bind(node, ctx, holder, {}, {}, Overloads(ctx.reader, ts_node_parent(node)));
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
