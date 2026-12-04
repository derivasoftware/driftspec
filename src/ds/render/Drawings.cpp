#include "drift/ds/render/Drawings.hpp"

#include <optional>

#include "drift/core/render/Svg.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace drift {
namespace ds {
namespace render {

std::string Drawings::svg(const model::Model& model, const model::Metamodel& metamodel, const Look& look, const std::string& diagram,
                          int width) {
  const std::optional<drift::core::render::IrDocument> document =
      IrExport(model, metamodel).document(model::Identity::ofDiagram(diagram).text());
  if (!document) return "";
  return svg(*document, look, width);
}

std::string Drawings::svg(const drift::core::render::IrDocument& document, const Look& look, int width) {
  return drift::core::render::Svg(look.theme(), look.notation())
      .render(document, width);  // as the svg writer drew it before it went (DS-474)
}

std::map<std::string, std::string> Drawings::of(const model::Model& model, const model::Metamodel& metamodel, const Look& look) {
  std::map<std::string, std::string> out;
  for (const auto& pair : model.entities()) {
    const model::Entity& d = pair.second;
    if (d.kind != model::Kind::Diagram || d.expected || d.field("kind") == "walkthrough") continue;
    const std::string name = model::Identity(d.id).diagramName();
    const std::string drawn = svg(model, metamodel, look, name, 0);
    if (!drawn.empty()) out[name] = drawn;
  }
  return out;
}

}  // namespace render
}  // namespace ds
}  // namespace drift
