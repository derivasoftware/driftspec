#ifndef DRIFTSPEC_RENDER_SEQUENCEBUILDER_HPP
#define DRIFTSPEC_RENDER_SEQUENCEBUILDER_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/core/render/Ir.hpp"
#include "drift/ds/axis/Cut.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/SequenceTree.hpp"
#include "drift/ds/query/Walk.hpp"

namespace drift {
namespace ds {
namespace render {

/// What a sequence diagram is built of, behaviour by behaviour (DS-369): its lifelines and messages, as the sequence
/// projector follows the calls.
class SequenceBuilder {
 public:
  /// Builds over `model`, its lifelines standing on `cut` and following the calls it says (DS-231).
  SequenceBuilder(const model::Model& model, const axis::Cut& cut) : model_(model), cut_(cut) {}

  std::vector<drift::core::render::IrNode> nodes;  ///< the lifelines, in the order they are met
  std::vector<drift::core::render::IrEdge> edges;  ///< the messages, each with its order
  int order = 0;                                   ///< the order the next message takes

  /// The closed box that stands for a type on the cut; empty when the type draws a lifeline of its own.
  std::string closedAround(const std::string& typeId) const;

  /// The lifeline of a closed box: one for everything inside it.
  std::string boxLine(const std::string& box);

  /// The lifeline of a participant (DS-232): the closed box that stands for it, the box itself when a box is
  /// named as a participant, or one lifeline for each object of the context.
  std::string lineOf(const std::string& typeId, const std::string& name, const std::string& behaviour);

  /// Whether the call that enters `behaviour` is followed into it.
  bool followed(const std::string& behaviour, int depth) const;
  /// The path a call is drawn into: the scenario it names, or every branch when it names none (DS-585).
  static std::string followed(const query::Taken& taken);

  std::string lifeline(const std::string& key, const std::string& label, const std::string& classifier, const std::string& typeId = "");

  std::string shortName(const std::string& id);

  /// Emits the messages of one behaviour; `selfLine` is the lifeline its subject runs on.
  /// `backLine` is whoever called it, where an early return goes. `path` is the scenario it follows: its name,
  /// "" for the default path that takes no named branch, or query::kEveryBranch for every branch, as written.
  /// Gives what its last return gives, when no branch drew an answer of its own; "" otherwise.
  std::string emit(const model::Entity& seq, const std::string& selfLine, const std::string& backLine, const std::string& path, int depth,
                   std::set<std::string>& stack);

 private:
  /// What a path that goes through a handler shows of its failure (DS-836): the handler is kept as a frame and, when the
  /// model knows exactly one step of its attempt on this path that can fail so, the steps after it are dropped. Gives
  /// that step and the failure it ends with.
  std::map<std::string, std::string> failureOn(const model::SequenceTree& tree, std::vector<query::Taken>& out_steps,
                                               std::set<std::string>& out_kept) const;
  /// Whether a frame is an attempt with a handler of that failure.
  bool handles(const std::string& frame, const std::string& failure) const;
  /// Whether the model knows that a step can end with that failure: it says so, or what it calls lets it escape.
  bool mayFail(const model::Entity& message, const std::string& failure) const;
  const model::Model& model_;
  const axis::Cut& cut_;                           // the cut the lifelines stand on, and the calls it follows (DS-231)
  std::map<std::string, std::string> lifelineOf_;  // key → lifeline id
  std::map<std::string, std::string> typeOf_;      // lifeline id → the type it is an object of (DS-585)
  std::set<std::string> boxLines_;                 // the lifelines that are closed boxes
  std::map<std::string, bool> expanded_;           // the behaviours expanded for this subject, and whether their body drew
                                                   // something: a later call is not drawn again, and is marked if it did (DIA-08)
};

}  // namespace render
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_RENDER_SEQUENCEBUILDER_HPP
