#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "drift/ds/api/LineStep.hpp"
#include "drift/ds/api/Workspace.hpp"

namespace {

/// One step of a design's line (DS-1153), between two versions of the smallest design that holds each kind of field:
/// a class gained and one lost, an enum's values (a list in the language) and a requirement's prose with commas in it.
/// The whole line over git is held by tests/integration/drift/ds/app/test_history_command.cpp.
class TestLineStep : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  static std::string shop(const std::string& colours, const std::string& why, const std::string& klass) {
    return "package shop {\n  module store {\n    requirement REQ-00001-1 {\n      title: the till\n      text: " + why +
           "\n    }\n    enum Colour {\n      values: " + colours + "\n    }\n    class " + klass + " {\n    }\n  }\n}\n";
  }

  nlohmann::json step() const {
    const drift::ds::api::Workspace before =
        drift::ds::api::Workspace::madeFor(metamodel, {{"shop.ds", shop("Red, Green", "it pays, it opens, it counts", "Cart")}});
    const drift::ds::api::Workspace after = drift::ds::api::Workspace::madeFor(
        metamodel, {{"shop.ds", shop("Red, Green, Blue", "it pays, it opens, it counts, at night", "Till")}});
    const auto overlay = after.overlayFrom(before, "r0", "r1");
    const drift::ds::api::LineStep line(before, after, overlay, {"class", "enum"});
    return nlohmann::json::parse(line.json({"r1", "a till", "ds", "2026-12-13", 7, ""}));
  }

  static nlohmann::json itemOf(const nlohmann::json& step, const std::string& key) {
    for (const nlohmann::json& item : step["items"])
      if (item["key"] == key) return item;
    return nullptr;
  }
};

TEST_F(TestLineStep, ItsRecordCarriesTheTickBesideWhatChanged) {
  const nlohmann::json s = step();
  EXPECT_EQ(s["revision"], "r1");
  EXPECT_EQ(s["title"], "a till");
  EXPECT_EQ(s["mr"], 7);
  EXPECT_EQ(s["entities"], nlohmann::json::parse("[5, 5]"));
  EXPECT_EQ(s["counts"], nlohmann::json::parse(R"({"added": 1, "changed": 2, "removed": 1})"));
}

TEST_F(TestLineStep, ItListsTheChangesInTheOrderOfTheirKinds) {
  const nlohmann::json s = step();  // kept: a range-for over step()["items"] would walk a temporary already gone
  std::vector<std::string> changes;
  for (const nlohmann::json& item : s["items"]) changes.push_back(item["change"]);
  const std::vector<std::string> order = {"added", "changed", "renamed", "revised", "merged", "moved", "removed"};
  std::size_t last = 0;
  for (const std::string& change : changes) {
    const std::size_t at = static_cast<std::size_t>(std::find(order.begin(), order.end(), change) - order.begin());
    EXPECT_LE(last, at) << change << " after a later kind";
    last = at;
  }
  EXPECT_EQ(changes, (std::vector<std::string>{"added", "changed", "changed", "removed"}));
}

TEST_F(TestLineStep, AnEnumsValuesAreTheItemsTheyGainedAndHowManyTheyHold) {
  const nlohmann::json colour = itemOf(step(), "shop@store::Colour");
  ASSERT_FALSE(colour.is_null());
  EXPECT_EQ(colour["fields"]["values"]["plus"], nlohmann::json::parse(R"(["Blue"])"));
  EXPECT_TRUE(colour["fields"]["values"]["minus"].empty());
  EXPECT_EQ(colour["fields"]["values"]["of"], 3);
}

TEST_F(TestLineStep, ProseWithCommasIsItsTextBeforeAndAfter) {
  const nlohmann::json req = itemOf(step(), "REQ-00001-1");
  ASSERT_FALSE(req.is_null());
  EXPECT_EQ(req["fields"]["text"], nlohmann::json::parse(R"(["it pays, it opens, it counts", "it pays, it opens, it counts, at night"])"));
}

}  // namespace
