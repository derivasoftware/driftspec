#include "ds/format/DescriptionFactory.hpp"

#include "ds/format/Descriptions.hpp"

namespace ds {
namespace format {

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::scene(const scene::SceneDocument& document) {
  return std::make_unique<SceneDescription>(document);
}

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::report(const check::Report& report, const std::string& workspace) {
  return std::make_unique<ReportDescription>(report, workspace);
}

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::answers(const std::vector<query::Answer>& answers) {
  return std::make_unique<AnswersDescription>(answers);
}

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::ir(const render::IrDocument& document) {
  return std::make_unique<IrDescription>(document);
}

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::layout(const render::IrDocument& document, const theme::Theme& theme,
                                                                              int width) {
  return std::make_unique<LayoutDescription>(document, theme, width);
}

std::unique_ptr<drift::core::format::ADescription> DescriptionFactory::cells(const render::IrDocument& document, const theme::Theme& theme,
                                                                             int width) {
  return std::make_unique<CellsDescription>(document, theme, width);
}

}  // namespace format
}  // namespace ds
