// A performance budget counts the instructions the product executes, not the milliseconds it takes (DDEV-1655).
//
// Milliseconds ask the machine as much as the product: the same hundred classes drew in 27 ms on an idle machine and
// in 156 ms on the same machine with every core busy. The instructions executed did not move (144,321,937 to
// 144,322,013 over twenty runs). So a budget is written "fewer than N instructions in a Release build" (CST-00001-4).
//
// The counter is prueba's (prueba::Instructions), the fleet's test harness. prueba is private, so a build with no
// copy of it (an outsider's, DS-914) has no counter, and the budget skips saying so, as it does where the machine
// cannot count (Windows, macOS, perf_event_paranoid above 2). A budget never falls back to the clock; the clock only
// guards against a hang (kHangSeconds), which every test checks first, so CI still catches a runaway.
#pragma once

#include <chrono>
#include <string>
#include <utility>

#include "BudgetCount.hpp"

#if __has_include(<prueba/Instructions.hpp>)
#include <prueba/Instructions.hpp>
#define DRIFTSPEC_BUDGET_COUNTER 1
#endif

namespace drift {
namespace ds {
namespace test {

/// The instructions a test's block executes, held to a budget of a Release build.
class Budget {
 public:
  /// The user-space instructions `block` executes, with the processes it starts and waits for (a command run
  /// through popen counts whole).
  template <typename Block>
  static BudgetCount count(Block&& block) {
    const auto start = std::chrono::steady_clock::now();
#ifdef DRIFTSPEC_BUDGET_COUNTER
    const prueba::Count c = prueba::Instructions::count(std::forward<Block>(block));
    BudgetCount counted{c.counted, c.instructions, c.counter, c.reason};
#else
    std::forward<Block>(block)();
    BudgetCount counted{false, 0, "",
                        "prueba's instruction counter is not reachable from this build (configure with "
                        "-DPRUEBA_INCLUDE_DIR=<prueba>/src/prueba/include or -DFETCHCONTENT_SOURCE_DIR_PRUEBA=<prueba>)"};
#endif
    counted.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return counted;
  }

  /// The hang guard: a block that took longer hung. Not a budget: thirty times the slowest of these blocks in any
  /// build (about a third of a second), so it fails on a runaway only, and it runs on every machine, the counter or not.
  static constexpr double kHangSeconds = 10;

  /// Why this build gives no budget its answer: no counter, or not a Release build (a budget is counted on Release,
  /// and a Debug build executes several times the instructions); empty when it does.
  static std::string whyNot(const BudgetCount& count) {
    if (!count.counted) return "no instruction counter: " + count.reason;
    const std::string type = DRIFTSPEC_BUILD_TYPE;
    if (type != "Release") return "the budget is counted on a Release build; this one is '" + type + "'";
    return "";
  }
};

}  // namespace test
}  // namespace ds
}  // namespace drift
