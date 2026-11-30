#ifndef DRIFTSPEC_RENDER_CALLSPROJECTOR_HPP
#define DRIFTSPEC_RENDER_CALLSPROJECTOR_HPP

#include <string>

#include "drift/core/render/Ir.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/render/IProjector.hpp"

namespace drift {
namespace ds {
namespace render {

/// A calls diagram (DS-674): who calls whom among the functions of a design, from the calls its behaviours write. A box
/// per function in the box of its module, an arrow from each caller to each function it calls, a dashed one to the
/// contract of a parameter called through it, and in a caller's box what it calls that the design does not declare.
class CallsProjector : public IProjector {
 public:
  CallsProjector(const model::Model& model, const model::Metamodel& metamodel) : model_(model), metamodel_(metamodel) {}
  drift::core::render::IrDocument project(const model::Entity& diagram) const override;

 private:
  /// A function's line, as a class diagram writes it: `+ ini_parse(filename: const char*, ...) -> int`.
  static std::string signatureOf(const model::Entity& function);

  const model::Model& model_;
  const model::Metamodel& metamodel_;
};

}  // namespace render
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_RENDER_CALLSPROJECTOR_HPP
