#ifndef DRIFTSPEC_RENDER_CALLERSPROJECTOR_HPP
#define DRIFTSPEC_RENDER_CALLERSPROJECTOR_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/core/render/Ir.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/query/Callers.hpp"
#include "drift/ds/render/IProjector.hpp"

namespace drift {
namespace ds {
namespace render {

/// A callers diagram (DS-677): every way to reach a function. By default an inverted tree, the function at the bottom
/// and its callers fanning up to the entry points, one box per function and one arrow per caller and callee saying
/// every place the call sits; with `show: stacks`, one column per way, a debugger's backtrace from #0 to the entry.
class CallersProjector : public IProjector {
 public:
  CallersProjector(const model::Model& model, const model::Metamodel& metamodel) : model_(model), metamodel_(metamodel) {}
  drift::core::render::IrDocument project(const model::Entity& diagram) const override;

 private:
  /// Shape (a): the callers of the targets as one graph, callers above what they call.
  drift::core::render::IrDocument tree(const std::vector<std::string>& targets, const query::Callers& callers) const;
  /// Shape (b): one container per stack, its frames from #0 at the top to its entry at the bottom.
  drift::core::render::IrDocument stacks(const std::vector<std::string>& targets, const query::Callers& callers) const;
  /// The cycles among the functions `order` holds, read upwards through `callers` (DS-943): each function to the
  /// strongly connected component it is in, found in one walk (Tarjan), so two functions share a number exactly when
  /// each reaches the other. An arrow closes a cycle when its two ends share one.
  static std::map<std::string, std::size_t> cyclesOf(const std::vector<std::string>& order, const query::Callers& callers);
  /// How a function is named in a box: its name, a method's or an operation's with its holder's.
  std::string nameOf(const std::string& id) const;
  /// What a function is in the reach: the target, an entry point, a public function, or nothing to say.
  std::string roleOf(const std::string& id, const std::vector<std::string>& targets, const query::Callers& callers) const;

  const model::Model& model_;
  const model::Metamodel& metamodel_;
};

}  // namespace render
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_RENDER_CALLERSPROJECTOR_HPP
