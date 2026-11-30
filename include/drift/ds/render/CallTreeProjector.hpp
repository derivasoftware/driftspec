#ifndef DRIFTSPEC_RENDER_CALLTREEPROJECTOR_HPP
#define DRIFTSPEC_RENDER_CALLTREEPROJECTOR_HPP

#include <string>

#include "drift/core/render/Ir.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/query/CallTree.hpp"
#include "drift/ds/render/IProjector.hpp"

namespace drift {
namespace ds {
namespace render {

/// A call tree (DS-675): a box per call, in rows by depth and in the order written, each arrow saying where the call
/// sits in its caller; in each box the exits that start in it (✖) and those of its callees that pass up through it (↑).
class CallTreeProjector : public IProjector {
 public:
  CallTreeProjector(const model::Model& model, const model::Metamodel& metamodel) : model_(model), metamodel_(metamodel) {}
  drift::core::render::IrDocument project(const model::Entity& diagram) const override;

 private:
  /// One node and everything below it, written into the document.
  void draw(const query::CallNode& node, drift::core::render::IrDocument& out) const;
  /// An exit as its line says it: `✖ open-failed → return -1`, `↑ read-failed → return -3 (from ini_parse_file)`.
  static std::string lineOf(const query::Exit& exit);

  const model::Model& model_;
  const model::Metamodel& metamodel_;
};

}  // namespace render
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_RENDER_CALLTREEPROJECTOR_HPP
