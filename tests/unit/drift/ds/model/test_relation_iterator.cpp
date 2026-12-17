#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "drift/ds/model/RelationIterator.hpp"

namespace {

using drift::ds::model::Relation;
using drift::ds::model::RelationIterator;

/// One step through a range of the model's relations (DS-1258): the relation at each position, and only those of a kind.
class TestRelationIterator : public ::testing::Test {
 protected:
  std::vector<Relation> relations{{"uses", "a", "b", {}, ""}, {"owns", "a", "c", {}, ""}, {"uses", "c", "a", {}, ""}};
  std::vector<std::size_t> positions{2, 0, 1};
  std::string any;
  std::string uses = "uses";
};

TEST_F(TestRelationIterator, ItStepsThroughThePositionsInTheirOrder) {
  std::vector<std::string> seen;
  const RelationIterator end(&relations, positions.data() + 3, positions.data() + 3, &any);
  for (RelationIterator it(&relations, positions.data(), positions.data() + 3, &any); it != end; ++it)
    seen.push_back((*it).from + ">" + (*it).to);
  EXPECT_EQ(seen, (std::vector<std::string>{"c>a", "a>b", "a>c"}));
}

TEST_F(TestRelationIterator, ItSkipsTheRelationsNotOfItsKind) {
  std::vector<std::string> seen;
  const RelationIterator end(&relations, positions.data() + 3, positions.data() + 3, &uses);
  for (RelationIterator it(&relations, positions.data(), positions.data() + 3, &uses); it != end; ++it) seen.push_back((*it).to);
  EXPECT_EQ(seen, (std::vector<std::string>{"a", "b"}));
}

TEST_F(TestRelationIterator, ItStandsOnTheModelsOwnRelation) {
  const RelationIterator it(&relations, positions.data(), positions.data() + 3, &any);
  EXPECT_EQ(&*it, &relations[2]);
}

TEST_F(TestRelationIterator, NothingOfItsKindLeftAndItIsAtTheEnd) {
  std::string none = "inherits";
  const RelationIterator begin(&relations, positions.data(), positions.data() + 3, &none);
  const RelationIterator end(&relations, positions.data() + 3, positions.data() + 3, &none);
  EXPECT_TRUE(begin == end);
  EXPECT_FALSE(begin != end);
}

TEST_F(TestRelationIterator, OnAChainItStepsFromEachPositionToItsNext) {
  const std::uint32_t next[] = {2, 0xFFFFFFFFu, 1};  // 0 -> 2 -> 1
  std::vector<std::string> seen;
  const RelationIterator end(&relations, 0xFFFFFFFFu, next, &any);
  for (RelationIterator it(&relations, 0u, next, &any); it != end; ++it) seen.push_back((*it).from + ">" + (*it).to);
  EXPECT_EQ(seen, (std::vector<std::string>{"a>b", "c>a", "a>c"}));
}

TEST_F(TestRelationIterator, OnAChainItSkipsTheRelationsNotOfItsKind) {
  const std::uint32_t next[] = {1, 2, 0xFFFFFFFFu};
  std::vector<std::string> seen;
  const RelationIterator end(&relations, 0xFFFFFFFFu, next, &uses);
  for (RelationIterator it(&relations, 0u, next, &uses); it != end; ++it) seen.push_back((*it).to);
  EXPECT_EQ(seen, (std::vector<std::string>{"b", "a"}));
}

}  // namespace
