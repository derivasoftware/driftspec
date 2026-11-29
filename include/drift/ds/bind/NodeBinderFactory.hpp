#ifndef DRIFTSPEC_BIND_NODEBINDERFACTORY_HPP
#define DRIFTSPEC_BIND_NODEBINDERFACTORY_HPP

#include <memory>
#include <vector>

#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/ExtensionBinder.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/bind/FormulaBinder.hpp"
#include "drift/ds/bind/INodeBinder.hpp"
#include "drift/ds/bind/MemberBinder.hpp"
#include "drift/ds/bind/MemberBodyBinder.hpp"
#include "drift/ds/bind/SignatureBinder.hpp"
#include "drift/ds/bind/TypeBinder.hpp"

namespace drift {
namespace ds {
namespace bind {

/// The one place that names the concrete node binders (DS-365, DS-404): it makes each, given the parts it uses, and
/// hands them back as the INodeBinder they are to the binder, in the order the table reads them.
class NodeBinderFactory {
 public:
  static std::vector<std::unique_ptr<INodeBinder>> make(const FieldBinder& fields, const AnnotationBinder& annotations,
                                                        const ExtensionBinder& extensions, const TypeBinder& types,
                                                        const SignatureBinder& signatures, const FormulaBinder& formulas,
                                                        const MemberBodyBinder& bodies, const MemberBinder& members);
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_NODEBINDERFACTORY_HPP
