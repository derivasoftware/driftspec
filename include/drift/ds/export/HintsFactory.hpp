#ifndef DRIFTSPEC_EXPORT_HINTSFACTORY_HPP
#define DRIFTSPEC_EXPORT_HINTSFACTORY_HPP

#include <memory>

#include "drift/ds/export/ILearntHints.hpp"

namespace drift {
namespace ds {
namespace exporter {

/// Where ds's ladder hints are made (DS-1082): what learns them is reached through ILearntHints.
class HintsFactory {
 public:
  /// ds's hints, knowing nothing yet: names, lineages and the kinds an element may move between (MatchHints).
  static std::unique_ptr<ILearntHints> of();
};

}  // namespace exporter
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_EXPORT_HINTSFACTORY_HPP
