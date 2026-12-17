#include <gtest/gtest.h>

#include "drift/ds/model/Model.hpp"

namespace {

/// Two literals are the same when they negate alike and compare the same names (DS-1255).
TEST(TestRuleLiteral, TwoAreTheSameOnlyWhenEveryFieldIs) {
  const drift::ds::model::RuleLiteral a{false, "door", "=", "open"};
  drift::ds::model::RuleLiteral b = a;
  EXPECT_EQ(a, b);
  b.negated = true;
  EXPECT_FALSE(a == b);
  b = a;
  b.right = "shut";
  EXPECT_FALSE(a == b);
}

}  // namespace
