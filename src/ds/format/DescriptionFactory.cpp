#include "drift/ds/format/DescriptionFactory.hpp"

#include <algorithm>

#include "drift/core/viewer/SceneDescription.hpp"
#include "drift/ds/format/Descriptions.hpp"
#include "drift/ds/scene/ModelIdentities.hpp"

namespace drift {
namespace ds {
namespace format {

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::scene(const drift::core::scene::SceneDocument& document) {
  return std::make_unique<drift::core::viewer::SceneDescription>(document, scene::ModelIdentities::shared());
}

std::vector<drift::core::scene::StyleProblem> DescriptionFactory::warnings(const drift::core::scene::SceneDocument& document) {
  // only the design's blocks have something to say: ds's own layer reads with no problem and matches no warning
  // (REQ-01750-1), so a scene with no block of the design is not resolved a second time for nothing (DS-1337)
  if (std::none_of(document.styles.begin(), document.styles.end(),
                   [](const drift::core::scene::StyleSource& s) { return s.layer != drift::core::scene::StyleLayer::Tool; }))
    return {};
  return drift::core::viewer::SceneDescription(document, scene::ModelIdentities::shared()).warnings();
}

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::report(const check::Report& report, const std::string& workspace) {
  return std::make_unique<ReportDescription>(report, workspace);
}

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::answers(const std::vector<query::Answer>& answers) {
  return std::make_unique<AnswersDescription>(answers);
}

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::ir(const drift::core::render::IrDocument& document) {
  return std::make_unique<IrDescription>(document);
}

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::layout(const drift::core::render::IrDocument& document,
                                                                              const render::Look& look, int width) {
  return std::make_unique<LayoutDescription>(document, look, width);
}

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::cells(const drift::core::render::IrDocument& document,
                                                                             const render::Look& look, int width) {
  return std::make_unique<CellsDescription>(document, look, width);
}

}  // namespace format
}  // namespace ds
}  // namespace drift
