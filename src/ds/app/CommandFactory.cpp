#include "drift/ds/app/CommandFactory.hpp"

#include "drift/core/emit/NotImplemented.hpp"
#include "drift/ds/app/Commands.hpp"

namespace drift {
namespace ds {
namespace app {

std::unique_ptr<ICommand> CommandFactory::of(const std::string& name) const {
  if (name == "check") return std::make_unique<CheckCommand>(metamodel_);
  if (name == "export") return std::make_unique<ExportCommand>(metamodel_);
  if (name == "delta") return std::make_unique<DeltaCommand>(metamodel_);
  if (name == "history") return std::make_unique<HistoryCommand>(metamodel_);
  if (name == "render") return std::make_unique<RenderCommand>(metamodel_, look_);
  if (name == "query") return std::make_unique<QueryCommand>(metamodel_);
  if (name == "manual") return std::make_unique<ManualCommand>(metamodel_);
  if (name == "skill") return std::make_unique<SkillCommand>(metamodel_);
  throw drift::core::emit::NotImplemented("", name, names());
}

std::vector<std::string> CommandFactory::names() { return {"check", "export", "delta", "history", "render", "query", "manual", "skill"}; }

}  // namespace app
}  // namespace ds
}  // namespace drift
