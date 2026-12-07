#include "drift/ds/render/Drawings.hpp"

#include <filesystem>
#include <map>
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

std::map<std::string, std::string> Drawings::of(const model::Model& model, const model::Metamodel& metamodel, const Look& look,
                                                const std::string& workspace) {
  std::map<std::string, std::string> out;
  for (const auto& pair : model.entities()) {
    const model::Entity& d = pair.second;
    if (d.kind != model::Kind::Diagram || d.expected || d.field("kind") == "walkthrough") continue;
    const std::string name = model::Identity(d.id).diagramName();
    std::optional<drift::core::render::IrDocument> document = IrExport(model, metamodel).document(d.id);
    if (!document) continue;
    fromWorkspace(workspace, *document);  // a card is what render draws, files named alike (REQ-00763-1)
    const std::string drawn = svg(*document, look, 0);
    if (!drawn.empty()) out[name] = drawn;
  }
  return out;
}

// a file is named in a drawing from the workspace, not as the door was given it (REQ-00763-1): the same design gives
// the same drawing from any folder, and an absolute path never leaves the machine in it
void Drawings::fromWorkspace(const std::string& workspace, drift::core::render::IrDocument& out_document) {
  if (workspace.empty()) return;
  // as the files are named, with '/' on every system (DS-915): on Windows the door may be given C:\\x\\shop
  const std::string given = std::filesystem::path(workspace).generic_string();
  const std::string folder = given.back() == '/' ? given : given + "/";
  const auto cut = [&folder](std::map<std::string, std::string>& refs) {
    const auto at = refs.find("location");
    if (at != refs.end() && at->second.rfind(folder, 0) == 0) at->second.erase(0, folder.size());
  };
  for (auto& node : out_document.nodes) cut(node.refs);
  for (auto& edge : out_document.edges) cut(edge.refs);
}

}  // namespace render
}  // namespace ds
}  // namespace drift
