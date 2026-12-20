#include "drift/ds/bind/NodeBinderFactory.hpp"

#include "drift/ds/bind/ArtefactBinder.hpp"
#include "drift/ds/bind/ClassBinder.hpp"
#include "drift/ds/bind/DeploymentBinder.hpp"
#include "drift/ds/bind/DiagramBinder.hpp"
#include "drift/ds/bind/EnumBinder.hpp"
#include "drift/ds/bind/FunctionBinder.hpp"
#include "drift/ds/bind/InterfaceBinder.hpp"
#include "drift/ds/bind/ModuleBinder.hpp"
#include "drift/ds/bind/PackageBinder.hpp"
#include "drift/ds/bind/RuleBinder.hpp"
#include "drift/ds/bind/SequenceBinder.hpp"
#include "drift/ds/bind/StateBinder.hpp"
#include "drift/ds/bind/StyleBinder.hpp"
#include "drift/ds/bind/UseCaseBinder.hpp"
#include "drift/ds/bind/VariableBinder.hpp"

namespace drift {
namespace ds {
namespace bind {

// the one place that names the concrete binders, each given the parts it uses (DS-365, DS-404)
std::vector<std::unique_ptr<INodeBinder>> NodeBinderFactory::make(const FieldBinder& fields, const AnnotationBinder& annotations,
                                                                  const ExtensionBinder& extensions, const TypeBinder& types,
                                                                  const SignatureBinder& signatures, const FormulaBinder& formulas,
                                                                  const MemberBodyBinder& bodies, const MemberBinder& members) {
  std::vector<std::unique_ptr<INodeBinder>> out;
  out.push_back(std::make_unique<ArtefactBinder>(fields, annotations, extensions));
  out.push_back(std::make_unique<PackageBinder>(fields, annotations));
  out.push_back(std::make_unique<ModuleBinder>(fields, annotations));
  out.push_back(std::make_unique<DeploymentBinder>(fields, annotations));
  out.push_back(std::make_unique<InterfaceBinder>(fields, annotations, signatures));
  out.push_back(std::make_unique<EnumBinder>(fields, annotations));
  out.push_back(std::make_unique<RuleBinder>(fields, annotations, formulas));
  out.push_back(std::make_unique<DiagramBinder>(fields, formulas));
  out.push_back(std::make_unique<UseCaseBinder>(fields, annotations, types, signatures));
  out.push_back(std::make_unique<StateBinder>(fields, annotations));
  out.push_back(std::make_unique<ClassBinder>(fields, annotations, extensions, members));
  out.push_back(std::make_unique<FunctionBinder>(signatures, bodies));
  out.push_back(std::make_unique<VariableBinder>(members));
  out.push_back(std::make_unique<SequenceBinder>(fields, annotations, types));
  out.push_back(std::make_unique<StyleBinder>());
  return out;
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
