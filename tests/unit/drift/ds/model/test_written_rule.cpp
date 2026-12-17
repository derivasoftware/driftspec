#include <gtest/gtest.h>

#include "drift/ds/model/Model.hpp"

namespace {

/// Two rules are the same when they compute the same state from the same literals, written in the same place (DS-1255).
TEST(TestWrittenRule, TwoAreTheSameOnlyWhenEveryFieldIs) {
  const drift::ds::model::WrittenRule a{"Open", {{false, "door", "=", "open"}}, {"a.ds", 5, 1, 5, 9}};
  drift::ds::model::WrittenRule b = a;
  EXPECT_EQ(a, b);
  b.literals.push_back({true, "lock", "", ""});
  EXPECT_FALSE(a == b);
  b = a;
  b.location.file = "b.ds";
  EXPECT_FALSE(a == b);
}

}  // namespace
