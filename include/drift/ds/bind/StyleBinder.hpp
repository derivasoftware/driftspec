#ifndef DRIFTSPEC_BIND_STYLEBINDER_HPP
#define DRIFTSPEC_BIND_STYLEBINDER_HPP

#include <string>
#include <vector>

#include "drift/ds/bind/INodeBinder.hpp"

namespace drift {
namespace ds {
namespace bind {

/// A style block (DS-1336): kept whole with where it is written, its text from just after its opening brace, for
/// driftcore to read as the design's layer of the presentation rules. ds reads none of its rules itself: driftcore's
/// reader says which it leaves out, and each is an error of the file where it is written (E-STYLE-RULE).
class StyleBinder : public INodeBinder {
 public:
  std::vector<std::string> kinds() const override;
  void bind(TSNode node, const BindContext& ctx) const override;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_STYLEBINDER_HPP
