#ifndef DRIFTSPEC_FORMAT_DESCRIPTIONFACTORY_HPP
#define DRIFTSPEC_FORMAT_DESCRIPTIONFACTORY_HPP

#include <memory>
#include <string>
#include <vector>

#include "drift/core/format/Description.hpp"
#include "drift/core/render/Ir.hpp"
#include "drift/core/scene/SceneDocument.hpp"
#include "drift/core/scene/StyleProblem.hpp"
#include "drift/ds/check/Report.hpp"
#include "drift/ds/query/Query.hpp"
#include "drift/ds/render/Look.hpp"

namespace drift {
namespace ds {
namespace format {

/// The document axis (DS-398): the one place that names the descriptions, one maker per document. A door asks it
/// for the description of its document, asks drift::core::emit::SinkFactory for the sink of its technology, and pairs them:
/// description.describe(sink). A description refers to the document it is given, so the document outlives it.
class DescriptionFactory {
 public:
  /// The scene, for the viewer.
  static std::unique_ptr<drift::core::format::ADescription> scene(const drift::core::scene::SceneDocument& document);
  /// What the scene's style rules leave to say (DS-1336): each rule left out, then each that matches nothing; none for a
  /// scene with no rules.
  static std::vector<drift::core::scene::StyleProblem> warnings(const drift::core::scene::SceneDocument& document);
  /// A check's report: its findings, its coverage and its counts; `workspace` is the workspace as it was given,
  /// which the report names where it says its open coverage is listed ("<workspace>" when empty).
  static std::unique_ptr<drift::core::format::ADescription> report(const check::Report& report, const std::string& workspace = "");
  /// A query's answers.
  static std::unique_ptr<drift::core::format::ADescription> answers(const std::vector<query::Answer>& answers);
  /// A diagram's render-IR (DS-418): the document IrExport made, as plantuml-render's contract writes it.
  static std::unique_ptr<drift::core::format::ADescription> ir(const drift::core::render::IrDocument& document);
  /// Where each node and route of a diagram goes, in cells measured as the theme measures a terminal's text.
  static std::unique_ptr<drift::core::format::ADescription> layout(const drift::core::render::IrDocument& document,
                                                                   const render::Look& look, int width);
  /// A diagram as the terminal's coloured cells, drawn in the theme.
  static std::unique_ptr<drift::core::format::ADescription> cells(const drift::core::render::IrDocument& document, const render::Look& look,
                                                                  int width);
};

}  // namespace format
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_FORMAT_DESCRIPTIONFACTORY_HPP
