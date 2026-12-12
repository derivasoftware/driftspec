#ifndef DRIFTSPEC_RENDER_DEPLOYMENTVIEW_HPP
#define DRIFTSPEC_RENDER_DEPLOYMENTVIEW_HPP

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/render/Ir.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/render/IProjector.hpp"

namespace drift {
namespace ds {
namespace render {

/// A deployment diagram (kind: deployment; DS-894 slice 4, DS-950 Q1): the deployments it includes drawn as
/// containers, each holding the modules and deployments it nests or captures. A box held by several containers the
/// drawing shows is drawn in each (I2); a copy outside its home is named by the path of its capture, drawn with a
/// dashed outline, and its home's path is its hover (Q7). The modules' relations are lifted onto the modules, each
/// keeping its kind, and drawn once: between the copies a deployment holds together, else from the copy in the box's
/// home (§2.1).
class DeploymentView : public IProjector {
 public:
  explicit DeploymentView(const model::Model& model) : model_(model) {}
  drift::core::render::IrDocument project(const model::Entity& diagram) const override;
  /// The deployments the diagram's includes name, each written as its identity or with ::*; what names anything else,
  /// or is in a spec not read, is left out.
  std::vector<std::string> deploymentsOf(const model::Entity& diagram) const;
  /// The drawing of those deployments, and of the relations between the modules they hold.
  drift::core::render::IrDocument project(const std::vector<std::string>& deployments) const;

 private:
  /// One container drawn for `deployment` under `node`, inside `parent`, and what it holds, as boxes and containers;
  /// `top` is the deployment drawn outermost that holds it.
  void place(const std::string& deployment, const std::string& node, const std::string& parent, const std::string& top,
             std::set<std::string>& visiting, drift::core::render::IrDocument& out) const;
  /// The module drawn that holds `id` in the model's tree, its home's; "" when none is drawn.
  std::string moduleOf(const std::string& id) const;
  /// The two copies a relation between modules `a` and `b` is drawn between (§2.1): the ones a deployment drawn holds
  /// together, else any; of several, the ones in the ends' homes. Empty when that still leaves several (Q7).
  std::pair<std::string, std::string> ends(const std::string& a, const std::string& b) const;

  const model::Model& model_;
  mutable std::map<std::string, std::vector<std::string>> copies_;  ///< each module drawn, and the nodes that draw it
  mutable std::map<std::string, std::string> topOf_;                ///< each module's node, and the outermost deployment over it
};

}  // namespace render
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_RENDER_DEPLOYMENTVIEW_HPP
