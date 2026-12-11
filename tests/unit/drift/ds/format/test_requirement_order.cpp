#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/format/RequirementOrder.hpp"

namespace {

using drift::ds::format::RequirementEntry;
using drift::ds::format::RequirementOrder;

/// The identities and depths of the entries, in the order RequirementOrder gives.
std::vector<std::string> ordered(const std::vector<RequirementEntry>& entries) {
  std::vector<std::string> out;
  for (const auto& place : RequirementOrder::of(entries)) out.push_back(entries[place.at].id + "/" + std::to_string(place.depth));
  return out;
}

}  // namespace

TEST(TestRequirementOrder, UseCasesThenRequirementsThenConstraintsThenOtherKinds) {
  EXPECT_EQ(ordered({{"C", "constraint", ""}, {"X", "other", ""}, {"R", "requirement", ""}, {"U", "usecase", ""}}),
            (std::vector<std::string>{"U/0", "R/0", "C/0", "X/0"}));
}

TEST(TestRequirementOrder, WhatRefinesFollowsItsParentOneDeeperSiblingsInTheOrderGiven) {
  EXPECT_EQ(ordered({{"B", "requirement", "S"}, {"S", "requirement", ""}, {"A", "requirement", "S"}, {"A1", "requirement", "A"}}),
            (std::vector<std::string>{"S/0", "B/1", "A/1", "A1/2"}));
}

TEST(TestRequirementOrder, AParentTheEntriesDoNotCarryMakesATop) {
  EXPECT_EQ(ordered({{"R", "requirement", "elsewhere"}}), (std::vector<std::string>{"R/0"}));
}

TEST(TestRequirementOrder, AnIdentityGivenTwiceIsListedOnceWhereItIsFirstReached) {  // the second's parent would close a cycle
  EXPECT_EQ(ordered({{"T", "requirement", ""}, {"A", "requirement", "T"}, {"B", "requirement", "A"}, {"A", "requirement", "B"}}),
            (std::vector<std::string>{"T/0", "A/1", "B/2"}));
}

TEST(TestRequirementOrder, ACycleWithNoTopIsNotReached) {  // as the report, the CSV and the page have always listed it
  EXPECT_TRUE(ordered({{"A", "requirement", "B"}, {"B", "requirement", "A"}}).empty());
}
