#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "drift/ds/model/RelationChains.hpp"

namespace {

using drift::ds::model::RelationChains;

std::vector<std::uint32_t> walk(const RelationChains& chains, std::uint32_t key) {
  std::vector<std::uint32_t> out;
  for (std::uint32_t at = chains.first(key); at != RelationChains::kEnd; at = chains.after(at)) out.push_back(at);
  return out;
}

/// The relations of each key threaded through their positions (DS-1256): each key's list in the order linked.
class TestRelationChains : public ::testing::Test {
 protected:
  RelationChains chains;
};

TEST_F(TestRelationChains, EachKeyKeepsItsPositionsInTheOrderLinked) {
  chains.link(1, 0);
  chains.link(0, 1);
  chains.link(1, 2);
  chains.link(1, 3);
  chains.link(0, 4);
  EXPECT_EQ(walk(chains, 1), (std::vector<std::uint32_t>{0, 2, 3}));
  EXPECT_EQ(walk(chains, 0), (std::vector<std::uint32_t>{1, 4}));
}

TEST_F(TestRelationChains, AKeyWithNoPositionHasNone) {
  chains.link(3, 0);
  EXPECT_EQ(chains.first(0), RelationChains::kEnd);  // below the last key linked
  EXPECT_EQ(chains.first(7), RelationChains::kEnd);  // past it
}

TEST_F(TestRelationChains, NextIsTheSameListReadWithoutTheChains) {
  chains.link(2, 0);
  chains.link(2, 1);
  const std::uint32_t* next = chains.next();
  EXPECT_EQ(next[0], 1u);
  EXPECT_EQ(next[1], RelationChains::kEnd);
}

TEST_F(TestRelationChains, ClearedTheyAreLinkedAgainFromNothing) {
  chains.link(0, 0);
  chains.link(0, 1);
  chains.clear();
  EXPECT_EQ(chains.first(0), RelationChains::kEnd);
  chains.link(0, 1);
  chains.link(0, 0);  // a new order: the list follows the links, not the positions
  EXPECT_EQ(walk(chains, 0), (std::vector<std::uint32_t>{1, 0}));
}

}  // namespace
