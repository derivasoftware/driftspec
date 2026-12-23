// @verifies VER-01478-1
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// Two versions of one design (REQ-01478-1): the class Cart renamed Basket with its members as they were, the
/// requirement it satisfies revised, a requirement nothing cites revised and reworded, and a sequence with a step put
/// in front of the two it had.
class TestWorkspaceDeltaMatch : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  static std::string design(const std::string& cart, const std::string& rev, const std::string& lone, const std::string& first) {
    return "package shop {\n  module store {\n"
           "    requirement REQ-00001-" +
           rev +
           " {\n      title: The cart shall total its lines\n    }\n"
           "    requirement REQ-00009-" +
           lone + " {\n      title: " + (lone == "1" ? "The till shall open" : "The till shall open at nine") +
           "\n    }\n"
           "    requirement REQ-00010-" +
           lone + " {\n      title: " + (lone == "1" ? "The till shall close" : "The till shall close at six") +
           "\n    }\n"
           "    class " +
           cart + " {\n      @requirement REQ-00001-" + rev +
           "\n"
           "      - lines: int\n      - owner: int\n      + total() -> int\n      + add(x: int) -> int\n    }\n"
           "    class Till {\n      + pay(x: int) -> int\n      + open() -> int\n      + close() -> int\n    }\n"
           "    sequence Till::pay {\n" +
           first + "      -> open()\n      -> close()\n    }\n  }\n}\n";
  }

  /// after's match against before, at `jobs`, read back as JSON: each pair after by before
  static std::map<std::string, nlohmann::json> pairs(const nlohmann::json& doc) {
    std::map<std::string, nlohmann::json> out;
    for (const auto& p : doc["pairs"]) out[p["before"].get<std::string>()] = p;
    return out;
  }

  nlohmann::json matched(std::size_t jobs) const {
    const auto before =
        drift::ds::api::Workspace::madeFor(metamodel, {{"shop.ds", design("Cart", "1", "1", "")}}, drift::ds::api::Output::Model, "", jobs);
    const auto after = drift::ds::api::Workspace::madeFor(metamodel, {{"shop.ds", design("Basket", "2", "2", "      -> pay(1)\n")}},
                                                          drift::ds::api::Output::Model, "", jobs);
    return nlohmann::json::parse(after.matchedFrom(before));
  }
};

/// The renamed class is found with its members, the revised requirement too, and every pair says what found it
/// (REQ-01478-1).
TEST_F(TestWorkspaceDeltaMatch, PairsTheRenamedClassWithItsMembers) {
  const auto p = pairs(matched(1));
  ASSERT_TRUE(p.count("shop@store::Cart"));
  EXPECT_EQ(p.at("shop@store::Cart")["after"], "shop@store::Basket");
  for (const char* member : {"lines", "owner", "total", "add"}) {
    const std::string was = std::string("shop@store::Cart::") + member;
    ASSERT_TRUE(p.count(was)) << was;
    EXPECT_EQ(p.at(was)["after"], std::string("shop@store::Basket::") + member);
    EXPECT_FALSE(p.at(was)["evidence"].get<std::string>().empty());
  }
  EXPECT_EQ(p.at("REQ-00001-1")["after"], "REQ-00001-2");
}

/// Two requirements nothing cites, in one module, each revised and reworded: their neighbours cannot tell them apart,
/// so each is the same artefact by its lineage, ds's hint (REQ-01477-1).
TEST_F(TestWorkspaceDeltaMatch, PairsARevisedRequirementByItsLineage) {
  const auto p = pairs(matched(1));
  for (const char* id : {"REQ-00009", "REQ-00010"}) {
    const std::string was = std::string(id) + "-1";
    ASSERT_TRUE(p.count(was)) << was;
    EXPECT_EQ(p.at(was)["after"], std::string(id) + "-2");
    EXPECT_EQ(p.at(was)["rule"], "lineage") << was;
  }
}

/// The step put in front is the one left unpaired; the two that were there are paired with the steps they became.
TEST_F(TestWorkspaceDeltaMatch, LeavesTheStepPutInFrontUnpaired) {
  const auto doc = matched(1);
  const auto p = pairs(doc);
  const std::string seq = "shop@store::Till::pay::sequence::";
  EXPECT_EQ(p.at(seq + "m0")["after"], seq + "m1");
  EXPECT_EQ(p.at(seq + "m1")["after"], seq + "m2");
  EXPECT_EQ(doc["unpaired"]["after"], nlohmann::json::array({seq + "m0"}));
  EXPECT_EQ(doc["unpaired"]["before"], nlohmann::json::array());
}

/// The same correspondence at any number of jobs (REQ-01478-1).
TEST_F(TestWorkspaceDeltaMatch, MatchesTheSameAtOneAndEightJobs) { EXPECT_EQ(matched(8), matched(1)); }

}  // namespace
