// What a budget counted (DDEV-1655): the instructions a block executed and the counter that counted them, or why
// nothing could.
#pragma once

#include <cstdint>
#include <string>

namespace drift {
namespace ds {
namespace test {

/// What a block executed: the count and its counter when it was counted, else why not.
struct BudgetCount {
  bool counted = false;
  std::uint64_t instructions = 0;
  std::string counter;
  std::string reason;
  /// How long the block took: for the hang guard only, never a budget.
  double seconds = 0;
};

}  // namespace test
}  // namespace ds
}  // namespace drift
