#ifndef DRIFTSPEC_BIND_INTERFACEBINDER_HPP
#define DRIFTSPEC_BIND_INTERFACEBINDER_HPP

#include <string>
#include <vector>

#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/bind/INodeBinder.hpp"
#include "drift/ds/bind/SignatureBinder.hpp"

namespace drift {
namespace ds {
namespace bind {

/// An interface of a box and its operations (DS-356): each operation's signature, and the use case it realises (DS-116).
class InterfaceBinder : public INodeBinder {
 public:
  InterfaceBinder(const FieldBinder& fields, const AnnotationBinder& annotations, const SignatureBinder& signatures)
      : fields_(fields), annotations_(annotations), signatures_(signatures) {}
  std::vector<std::string> kinds() const override;
  void bind(TSNode node, const BindContext& ctx) const override;

 private:
  const FieldBinder& fields_;
  const AnnotationBinder& annotations_;
  const SignatureBinder& signatures_;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_INTERFACEBINDER_HPP
