#ifndef DRIFTSPEC_RENDER_REQUIREMENTPROJECTOR_HPP
#define DRIFTSPEC_RENDER_REQUIREMENTPROJECTOR_HPP

#include "drift/core/render/Ir.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/render/IProjector.hpp"

namespace drift {
namespace ds {
namespace render {

/// A requirement diagram (DS-369): the requirements and what answers to each, as the boxes that stand for them.
class RequirementProjector : public IProjector {
 public:
  RequirementProjector(const model::Model& model, const model::Metamodel& metamodel) : model_(model), metamodel_(metamodel) {}
  drift::core::render::IrDocument project(const model::Entity& diagram) const override;

 private:
  static bool isArtefact(const model::Entity& e);

  const model::Model& model_;
  const model::Metamodel& metamodel_;
};

}  // namespace render
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_RENDER_REQUIREMENTPROJECTOR_HPP
