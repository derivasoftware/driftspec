#include "drift/ds/render/IrExport.hpp"

#include "drift/ds/render/ProjectorFactory.hpp"

namespace drift {
namespace ds {
namespace render {

std::vector<std::string> IrExport::diagrams() const {
  std::vector<std::string> out;
  for (const auto& pair : model_.entities()) {
    if (pair.second.kind == model::Kind::Diagram) out.push_back(pair.first);
  }
  return out;
}

// The projector of the diagram's kind draws its body; the head every document opens with, and the writing, pretty-printed
// when asked, are this one's.
std::optional<drift::core::render::IrDocument> IrExport::document(const std::string& diagramId) const {
  const model::Entity* diagram = model_.find(diagramId);
  if (!diagram || diagram->kind != model::Kind::Diagram) return std::nullopt;
  drift::core::render::IrDocument ir = ProjectorFactory::of(diagram->field("kind"), model_, metamodel_)->project(*diagram);
  documentHead(*diagram, ir);
  sayEmpty(ir);
  return ir;
}

void IrExport::documentHead(const model::Entity& diagram, drift::core::render::IrDocument& out_document) {
  const std::string kind = diagram.field("kind");
  out_document.kind = kind.empty() ? "class" : kind;
  out_document.title = diagram.name;
}

void IrExport::sayEmpty(drift::core::render::IrDocument& out_document) {
  if (!out_document.notice.empty() || out_document.kind == "walkthrough") return;  // the viewer shows a walkthrough
  if (out_document.table) {
    if (out_document.table->columns.empty())
      out_document.notice = "A table with one column is not drawn: write a second column.";
    else if (out_document.table->rows.empty())
      out_document.notice = "No row selected: nothing answers the table's for and where.";
  } else if (out_document.nodes.empty() && out_document.edges.empty()) {
    out_document.notice = "Nothing selected: include names nothing this diagram draws.";
  }
}

}  // namespace render
}  // namespace ds
}  // namespace drift
