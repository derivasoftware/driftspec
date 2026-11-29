#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/machine/Jump.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

/// The jumps of a state machine, from the records the binder reads its transitions into (DS-250, DS-384).
TEST(TestJump, EachTransitionIsAJumpWithItsEventAndItsGuard) {
  drift::ds::model::Entity machine;
  machine.transitions = {{"Open", "Paid", "pay", "enough", "note", {}}, {"Paid", "Shipped", "ship", "", "", {}}};
  const std::vector<drift::ds::machine::Jump> jumps = drift::ds::machine::Jump::of(machine);
  ASSERT_EQ(jumps.size(), 2u);
  EXPECT_EQ(jumps[0].from, "Open");
  EXPECT_EQ(jumps[0].to, "Paid");
  EXPECT_EQ(jumps[0].event, "pay");
  EXPECT_EQ(jumps[0].guard, "enough");
  EXPECT_EQ(jumps[1].event, "ship");
  EXPECT_TRUE(jumps[1].guard.empty());
}

}  // namespace
