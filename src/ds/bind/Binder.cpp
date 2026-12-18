#include "drift/ds/bind/Binder.hpp"

#include "drift/ds/bind/NodeBinderFactory.hpp"

namespace drift {
namespace ds {
namespace bind {

Binder::Binder(model::Model& model, const model::Metamodel& metamodel)
    : model_(model),
      metamodel_(metamodel),
      binders_(NodeBinderFactory::make(fields_, annotations_, extensions_, types_, signatures_, formulas_, bodies_, members_)) {}

void Binder::bind(const drift::core::parse::ParsedFile& file, Fragment* record) {
  const drift::core::parse::TreeReader reader(file);
  if (!dispatch_) {  // the table, from the grammar the first file was parsed with: a workspace is read by one grammar (DS-374)
    std::vector<const INodeBinder*> table;
    for (const auto& binder : binders_) table.push_back(binder.get());
    dispatch_.emplace(reader.language(), table);
  }
  const BindContext ctx{model_, notes_, reader, metamodel_, *dispatch_, "", "", record};
  ctx.children(reader.root());
}

void Binder::replay(const Fragment& fragment) { fragment.replay(model_, notes_); }

}  // namespace bind
}  // namespace ds
}  // namespace drift
