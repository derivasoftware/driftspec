#include <gtest/gtest.h>

#include "drift/ds/model/Spelling.hpp"

namespace {

using drift::ds::model::Spelling;

TEST(TestSpelling, OneLetterAddedDroppedChangedOrSwappedIsOneEditApart) {
  EXPECT_TRUE(Spelling::oneEditApart("Stock", "Stocks"));
  EXPECT_TRUE(Spelling::oneEditApart("Stock", "Stck"));
  EXPECT_TRUE(Spelling::oneEditApart("Stock", "Stack"));
  EXPECT_TRUE(Spelling::oneEditApart("Stokc", "Stock"));
}

TEST(TestSpelling, TheSameNameAndNamesFurtherApartAreNot) {
  EXPECT_FALSE(Spelling::oneEditApart("Stock", "Stock"));
  EXPECT_FALSE(Spelling::oneEditApart("Stock", "Stick2"));
  EXPECT_FALSE(Spelling::oneEditApart("Stock", "Order"));
}

}  // namespace
