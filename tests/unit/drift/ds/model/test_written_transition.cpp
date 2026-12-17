#include <gtest/gtest.h>

#include "drift/ds/model/Model.hpp"

namespace {

/// Two transitions are the same when every field is, where each is written included (DS-1255).
TEST(TestWrittenTransition, TwoAreTheSameOnlyWhenEveryFieldIs) {
  const drift::ds::model::WrittenTransition a{"Idle", "Busy", "go", "ready", "done", {"a.ds", 3, 1, 3, 9}};
  drift::ds::model::WrittenTransition b = a;
  EXPECT_EQ(a, b);
  b.guard = "set";
  EXPECT_FALSE(a == b);
  b = a;
  b.location.column = 2;
  EXPECT_FALSE(a == b);
}

}  // namespace
