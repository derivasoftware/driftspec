#ifndef DRIFTSPEC_RENDER_DRAWINGS_HPP
#define DRIFTSPEC_RENDER_DRAWINGS_HPP

#include <map>
#include <string>

#include "drift/core/render/Ir.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/render/Look.hpp"

namespace drift {
namespace ds {
namespace render {

/// A diagram drawn in svg (DS-470): the one path from a diagram to its drawing, that `ds render <ws> <D> -f svg` and
/// a walkthrough's cards both take, so a card is exactly what render draws. It is render's (DS-474): the diagram's IR
/// exported from the model and drawn by Svg, below every door, so see-design draws through it.
class Drawings {
 public:
  /// One diagram, by name, drawn in svg and wrapped to `width` pixels (0: none); "" when there is no such diagram.
  static std::string svg(const model::Model& model, const model::Metamodel& metamodel, const Look& look, const std::string& diagram,
                         int width);
  /// The same, of a diagram's document already exported.
  static std::string svg(const drift::core::render::IrDocument& document, const Look& look, int width);
  /// Every diagram of the workspace but a walkthrough, by name, each drawn as svg draws it alone.
  /// Every one is named from `workspace` as fromWorkspace names it, as render names a diagram's files.
  static std::map<std::string, std::string> of(const model::Model& model, const model::Metamodel& metamodel, const Look& look,
                                               const std::string& workspace = "");
  /// Each file a drawing names, named from `workspace` as the door gave it, when it lies there (REQ-00763-1).
  static void fromWorkspace(const std::string& workspace, drift::core::render::IrDocument& out_document);
};

}  // namespace render
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_RENDER_DRAWINGS_HPP
