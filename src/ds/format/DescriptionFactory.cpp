#include "drift/ds/format/DescriptionFactory.hpp"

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
  if (document.styles.empty()) return {};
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
