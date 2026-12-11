#include "drift/ds/format/FormatFactory.hpp"

#include "drift/ds/format/ReportPage.hpp"
#include "drift/ds/format/RequirementsCsv.hpp"
#include "drift/ds/format/RequirementsTable.hpp"
#include "drift/ds/format/ViewerPage.hpp"

namespace drift {
namespace ds {
namespace format {

std::map<std::string, std::unique_ptr<drift::core::format::IFormat<scene::SceneDocument>>> FormatFactory::scene() {
  std::map<std::string, std::unique_ptr<drift::core::format::IFormat<scene::SceneDocument>>> out;
  out["html"] = std::make_unique<ViewerPage>();
  out["report"] = std::make_unique<ReportPage>();    // DS-197
  out["csv"] = std::make_unique<RequirementsCsv>();  // DS-195
  out["md"] = std::make_unique<RequirementsTable>();
  return out;
}

}  // namespace format
}  // namespace ds
}  // namespace drift
