#ifndef DRIFTSPEC_BIND_ENUMBINDER_HPP
#define DRIFTSPEC_BIND_ENUMBINDER_HPP

#include <string>
#include <vector>

#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/bind/INodeBinder.hpp"

namespace drift {
namespace ds {
namespace bind {

/// An enum and its values (DS-356).
class EnumBinder : public INodeBinder {
 public:
  EnumBinder(const FieldBinder& fields, const AnnotationBinder& annotations) : fields_(fields), annotations_(annotations) {}
  std::vector<std::string> kinds() const override;
  void bind(TSNode node, const BindContext& ctx) const override;

 private:
  const FieldBinder& fields_;  ///< the fields of its body, a note among them (REQ-00032-2)
  const AnnotationBinder& annotations_;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_ENUMBINDER_HPP
