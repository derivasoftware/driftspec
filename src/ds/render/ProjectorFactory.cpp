#include "drift/ds/render/ProjectorFactory.hpp"

#include "drift/ds/render/CallTreeProjector.hpp"
#include "drift/ds/render/CallersProjector.hpp"
#include "drift/ds/render/CallsProjector.hpp"
#include "drift/ds/render/ClassProjector.hpp"
#include "drift/ds/render/DeploymentView.hpp"
#include "drift/ds/render/RequirementProjector.hpp"
#include "drift/ds/render/SequenceProjector.hpp"
#include "drift/ds/render/StateProjector.hpp"
#include "drift/ds/render/TableProjector.hpp"
#include "drift/ds/render/TourProjector.hpp"

namespace drift {
namespace ds {
namespace render {

std::unique_ptr<IProjector> ProjectorFactory::of(const std::string& kind, const model::Model& model, const model::Metamodel& metamodel) {
  if (kind == "sequence") return std::make_unique<SequenceProjector>(model, metamodel);
  if (kind == "tour") return std::make_unique<TourProjector>(model, metamodel);
  if (kind == "requirement") return std::make_unique<RequirementProjector>(model, metamodel);
  if (kind == "state") return std::make_unique<StateProjector>(model, metamodel);
  if (kind == "table") return std::make_unique<TableProjector>(model, metamodel);
  if (kind == "calls") return std::make_unique<CallsProjector>(model, metamodel);
  if (kind == "calltree") return std::make_unique<CallTreeProjector>(model, metamodel);
  if (kind == "callers") return std::make_unique<CallersProjector>(model, metamodel);
  if (kind == "deployment") return std::make_unique<DeploymentView>(model);
  return std::make_unique<ClassProjector>(model, metamodel);
}

}  // namespace render
}  // namespace ds
}  // namespace drift
