#ifndef DRIFTSPEC_EXPORT_ILEARNTHINTS_HPP
#define DRIFTSPEC_EXPORT_ILEARNTHINTS_HPP

#include "drift/core/delta/IMatchHints.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace exporter {

/// The hints driftcore's ladder asks, learnt from the models of the versions it matches (DS-1082): a history adds each
/// version's model as it reads it, and the ladder asks what it has learnt of all of them. HintsFactory makes ds's.
class ILearntHints {
 public:
  virtual ~ILearntHints() = default;
  /// Learns what `model`'s entities tell the ladder; called once for each version.
  virtual void add(const model::Model& model) = 0;
  /// What it has learnt, as the ladder asks it.
  virtual const drift::core::delta::IMatchHints& asked() const = 0;
};

}  // namespace exporter
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_EXPORT_ILEARNTHINTS_HPP
