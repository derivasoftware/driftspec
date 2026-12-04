#ifndef DRIFTSPEC_BIND_SEQUENCEBINDER_HPP
#define DRIFTSPEC_BIND_SEQUENCEBINDER_HPP

#include <set>
#include <string>
#include <vector>

#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/ExtensionBinder.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/bind/INodeBinder.hpp"
#include "drift/ds/bind/SignatureBinder.hpp"
#include "drift/ds/bind/TypeBinder.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace bind {

/// A sequence (DS-356): the behaviour of an operation, its steps and the frames that hold them, an alt in two
/// branches; its messages are kept for the checker to type.
class SequenceBinder : public INodeBinder {
 public:
  SequenceBinder(const FieldBinder& fields, const AnnotationBinder& annotations, const TypeBinder& types)
      : fields_(fields), annotations_(annotations), types_(types) {}
  std::vector<std::string> kinds() const override;
  void bind(TSNode node, const BindContext& ctx) const override;

 private:
  // every method binds through its context: the model and the notes are written there and nowhere else (DS-354)
  void bindSteps(const BindContext& ctx, TSNode node, const model::Entity& sequence, const std::string& holder, int& out_order,
                 int& out_frames) const;
  /// One side of an alt (DS-172): a frame of kind branch the alt contains, `side` its place in the order written.
  std::string branch(const BindContext& ctx, TSNode at, const std::string& sequence, const std::string& alt, int side,
                     const std::string& name, const std::string& condition, const std::string& scenario) const;
  const FieldBinder& fields_;
  const AnnotationBinder& annotations_;
  const TypeBinder& types_;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_SEQUENCEBINDER_HPP
