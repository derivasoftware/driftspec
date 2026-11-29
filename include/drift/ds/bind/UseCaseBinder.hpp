#ifndef DRIFTSPEC_BIND_USECASEBINDER_HPP
#define DRIFTSPEC_BIND_USECASEBINDER_HPP

#include <string>
#include <vector>

#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/bind/INodeBinder.hpp"
#include "drift/ds/bind/SignatureBinder.hpp"
#include "drift/ds/bind/TypeBinder.hpp"

namespace drift {
namespace ds {
namespace bind {

/// A use case (DS-77, DS-356): a contract of what goes in, what comes out and the outcomes it may end in, a
/// specific one keeping the signature and the outcomes of the generic one it specialises.
class UseCaseBinder : public INodeBinder {
 public:
  UseCaseBinder(const FieldBinder& fields, const AnnotationBinder& annotations, const TypeBinder& types, const SignatureBinder& signatures)
      : fields_(fields), annotations_(annotations), types_(types), signatures_(signatures) {}
  std::vector<std::string> kinds() const override;
  void bind(TSNode node, const BindContext& ctx) const override;

 private:
  const FieldBinder& fields_;
  const AnnotationBinder& annotations_;
  const TypeBinder& types_;
  const SignatureBinder& signatures_;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_USECASEBINDER_HPP
