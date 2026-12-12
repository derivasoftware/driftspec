#ifndef DRIFTSPEC_BIND_DEPLOYMENTBINDER_HPP
#define DRIFTSPEC_BIND_DEPLOYMENTBINDER_HPP

#include <string>
#include <vector>

#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/bind/INodeBinder.hpp"

namespace drift {
namespace ds {
namespace bind {

/// A deployment (DS-894 D1, DS-950): what is built and shipped, a box qualified where it is written, as a module is. Its
/// kind and version are fields; the modules and deployments nested in it are its own (their home), and @contains holds
/// one declared elsewhere, which keeps its home there (a capture).
class DeploymentBinder : public INodeBinder {
 public:
  DeploymentBinder(const FieldBinder& fields, const AnnotationBinder& annotations) : fields_(fields), annotations_(annotations) {}
  std::vector<std::string> kinds() const override;
  void bind(TSNode node, const BindContext& ctx) const override;

 private:
  const FieldBinder& fields_;
  const AnnotationBinder& annotations_;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_DEPLOYMENTBINDER_HPP
