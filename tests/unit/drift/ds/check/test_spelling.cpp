#include <gtest/gtest.h>

#include "drift/ds/check/Spelling.hpp"

using drift::ds::check::Spelling;

// One letter added, dropped or changed, or two neighbours swapped, is one edit; the same word, or two edits, is not
// (DS-584, COR-04).
TEST(TestSpelling, OneEditApartIsOneLetterAddedDroppedChangedOrTwoNeighboursSwapped) {
  EXPECT_TRUE(Spelling::oneEditApart("statu", "status"));    // dropped
  EXPECT_TRUE(Spelling::oneEditApart("statuss", "status"));  // added
  EXPECT_TRUE(Spelling::oneEditApart("statis", "status"));   // changed
  EXPECT_TRUE(Spelling::oneEditApart("sttaus", "status"));   // two neighbours swapped
  EXPECT_FALSE(Spelling::oneEditApart("status", "status"));  // the same word is no misspelling
  EXPECT_FALSE(Spelling::oneEditApart("stat", "status"));    // two dropped
  EXPECT_FALSE(Spelling::oneEditApart("mentor", "status"));
}
