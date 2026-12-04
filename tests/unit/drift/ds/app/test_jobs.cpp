#include <gtest/gtest.h>

#include "drift/ds/app/Jobs.hpp"

namespace {

using drift::ds::app::Jobs;

/// -j and --jobs take a whole number, 1 or more, and say so in words (DS-859, LANG-06).
TEST(TestJobs, AWholeNumberOfOneOrMoreIsTaken) {
  EXPECT_EQ(Jobs::why("1"), "");
  EXPECT_EQ(Jobs::why("16"), "");
}

TEST(TestJobs, ZeroAWordOrAFractionIsToldWhatItTakes) {
  EXPECT_EQ(Jobs::why("0"), "takes a whole number, 1 or more, not 0");
  EXPECT_EQ(Jobs::why("two"), "takes a whole number, 1 or more, not two");
  EXPECT_EQ(Jobs::why("1.5"), "takes a whole number, 1 or more, not 1.5");
  EXPECT_EQ(Jobs::why(""), "takes a whole number, 1 or more, not ");
}

}  // namespace
