// @verifies VER-01477-1
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// A member pulled up to the class its owner derives from (REQ-01477-1, as driftcore's REQ-01496-1 asks of the tool): ds tells the ladder
/// which class of the version after derives from which, from its inherits, so the member pairs with the one it was.
class TestWorkspacePullUp : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  // Box loses a total of the same content as Cart's, so content alone cannot tell which went up: only what Cart
  // derives from can (the lift round, after content).
  static std::string design(bool up, bool derives) {
    const std::string total = "      + total(x: int) -> int\n";
    return "package shop {\n  module store {\n"
           "    class Base {\n" +
           std::string(up ? total : "") +
           "      + id() -> int\n    }\n"
           "    class Cart" +
           std::string(derives ? " : Base" : "") + " {\n" + (up ? "" : total) +
           "      + add(x: int) -> int\n    }\n"
           "    class Box {\n" +
           (up ? "" : total) + "      + size() -> int\n    }\n  }\n}\n";
  }

  std::map<std::string, nlohmann::json> pairs(bool derives) const {
    const auto before =
        drift::ds::api::Workspace::madeFor(metamodel, {{"shop.ds", design(false, derives)}}, drift::ds::api::Output::Model, "", 1);
    const auto after =
        drift::ds::api::Workspace::madeFor(metamodel, {{"shop.ds", design(true, derives)}}, drift::ds::api::Output::Model, "", 1);
    const nlohmann::json doc = nlohmann::json::parse(after.matchedFrom(before));  // held: a loop over a temporary's member dangles
    std::map<std::string, nlohmann::json> out;
    for (const auto& p : doc["pairs"]) out[p["before"].get<std::string>()] = p;
    return out;
  }
};

/// Cart derives from Base, and its total moves up to Base: the two are one member, by the lifted rule.
TEST_F(TestWorkspacePullUp, AMemberMovedUpToTheClassItsOwnerDerivesFromPairsWithTheOneItWas) {
  const auto p = pairs(true);
  ASSERT_TRUE(p.count("shop@store::Cart::total")) << nlohmann::json(p).dump();
  EXPECT_EQ(p.at("shop@store::Cart::total")["after"], "shop@store::Base::total");
  EXPECT_EQ(p.at("shop@store::Cart::total")["rule"], "lifted");
}

/// The same move where Cart derives from nothing: ds says no class derives from Base, nothing is lifted, and with
/// Box's twin gone too the content tells nothing: Cart's total stays unpaired.
TEST_F(TestWorkspacePullUp, NothingIsLiftedWhenTheOwnerDerivesFromNothing) {
  const auto p = pairs(false);
  ASSERT_TRUE(p.count("shop@store::Cart")) << nlohmann::json(p).dump();  // the match ran: the class pairs by its key
  EXPECT_EQ(p.count("shop@store::Cart::total"), 0u);                     // and its total stays unpaired
}

}  // namespace
