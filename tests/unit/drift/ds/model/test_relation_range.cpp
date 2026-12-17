#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "drift/ds/model/RelationRange.hpp"

namespace {

using drift::ds::model::Relation;
using drift::ds::model::RelationRange;

std::vector<std::string> ends(const RelationRange& range) {
  std::vector<std::string> out;
  for (const Relation& r : range) out.push_back(r.kind + " " + r.from + ">" + r.to);
  return out;
}

/// Relations read in place (DS-1258, CST-00030-1): the model's relations at a list of positions, of a kind or any.
class TestRelationRange : public ::testing::Test {
 protected:
  std::vector<Relation> relations{{"uses", "a", "b", {}, ""}, {"owns", "a", "c", {}, ""}, {"uses", "c", "a", {}, ""}};
  std::vector<std::size_t> positions{0, 1, 2};
};

TEST_F(TestRelationRange, ItWalksTheRelationsAtItsPositionsInPlace) {
  const RelationRange range(relations, positions);
  EXPECT_EQ(ends(range), (std::vector<std::string>{"uses a>b", "owns a>c", "uses c>a"}));
  EXPECT_EQ(&*range.begin(), &relations[0]);
}

TEST_F(TestRelationRange, ItKeepsToItsKind) {
  const RelationRange range(relations, positions, "uses");
  EXPECT_EQ(ends(range), (std::vector<std::string>{"uses a>b", "uses c>a"}));
  EXPECT_FALSE(range.empty());
  EXPECT_TRUE(RelationRange(relations, positions, "inherits").empty());
}

TEST_F(TestRelationRange, ARangeOfNothingIsEmpty) {
  const RelationRange none;
  EXPECT_TRUE(none.empty());
  EXPECT_TRUE(ends(none).empty());
  EXPECT_TRUE(RelationRange(relations, std::vector<std::size_t>{}).empty());
}

TEST_F(TestRelationRange, PositionsItOwnsGoWithItWhenMoved) {
  RelationRange owned(relations, std::vector<std::size_t>{2, 0});
  const RelationRange moved(std::move(owned));
  EXPECT_EQ(ends(moved), (std::vector<std::string>{"uses c>a", "uses a>b"}));
}

TEST_F(TestRelationRange, ItsKindIsItsOwnCopy) {
  std::string kind = "owns";
  const RelationRange range(relations, positions, kind);
  kind = "uses";  // the caller's string changes; the range keeps the kind it was made with
  EXPECT_EQ(ends(range), std::vector<std::string>{"owns a>c"});
}

TEST_F(TestRelationRange, OnAChainItWalksTheKeysRelationsInPlace) {
  const std::uint32_t next[] = {2, 0xFFFFFFFFu, 0xFFFFFFFFu};  // a key's chain: 0 -> 2
  const RelationRange range(relations, 0u, next);
  EXPECT_EQ(ends(range), (std::vector<std::string>{"uses a>b", "uses c>a"}));
  EXPECT_EQ(&*range.begin(), &relations[0]);
  EXPECT_TRUE(RelationRange(relations, 1u, next, "uses").empty());  // the chain 1 holds only an owns
}

}  // namespace
