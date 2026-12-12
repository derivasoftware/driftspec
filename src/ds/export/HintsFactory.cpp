#include "drift/ds/export/HintsFactory.hpp"

#include "drift/ds/export/MatchHints.hpp"

namespace drift {
namespace ds {
namespace exporter {

std::unique_ptr<ILearntHints> HintsFactory::of() { return std::make_unique<MatchHints>(); }

}  // namespace exporter
}  // namespace ds
}  // namespace drift
