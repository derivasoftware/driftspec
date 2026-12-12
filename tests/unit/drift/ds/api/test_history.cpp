#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "drift/ds/api/History.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// A design's history (DS-1082): versions that read become steps, one equal to the last or one that does not read
/// adds none, and the whole is the boxes' lives with one tick per step.
class TestHistory : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  static drift::ds::api::Files shop(const std::string& classes) {
    return {{"design/shop.ds", "package shop {\n  module store {\n" + classes + "  }\n}\n"}};
  }
};

TEST_F(TestHistory, AVersionThatDoesNotReadOrEqualsTheLastAddsNoStep) {
  drift::ds::api::History history(metamodel);
  EXPECT_EQ(drift::ds::api::LeftOut::No, history.add("r0", "first", "a", "2026-12-01", shop("    class Cart {\n    }\n"), {"design"}));
  EXPECT_EQ(drift::ds::api::LeftOut::Same, history.add("r1", "same", "a", "2026-12-02", shop("    class Cart {\n    }\n"), {"design"}));
  EXPECT_EQ(drift::ds::api::LeftOut::Unread,
            history.add("r2", "broken", "a", "2026-12-03", {{"design/shop.ds", "package shop {\n"}}, {"design"}));
  EXPECT_EQ(drift::ds::api::LeftOut::NoFiles, history.add("r3", "none", "a", "2026-12-04", {}, {"design"}));
  EXPECT_EQ(drift::ds::api::LeftOut::No,
            history.add("r4", "a till", "a", "2026-12-05", shop("    class Cart {\n    }\n    class Till {\n    }\n"), {"design"}));
  EXPECT_EQ(history.steps(), 2u);
  EXPECT_EQ(history.last().begin()->second.find("Till") != std::string::npos, true);
}

TEST_F(TestHistory, ItIsWrittenAsTheLivesAndOneTickPerStep) {
  drift::ds::api::History history(metamodel);
  history.add("r0", "first", "ann", "2026-12-01", shop("    class Cart {\n    }\n"), {"design"});
  history.add("r1", "a till", "bob", "2026-12-02", shop("    class Cart {\n    }\n    class Till {\n    }\n"), {"design"});
  const auto doc = nlohmann::json::parse(history.json());
  ASSERT_EQ(doc["ticks"].size(), 2u);
  EXPECT_EQ(doc["ticks"][1]["revision"], "r1");
  EXPECT_EQ(doc["ticks"][1]["author"], "bob");
  EXPECT_EQ(doc["ticks"][1]["counts"]["added"], 1);
  EXPECT_EQ(doc["lives"], nlohmann::json::parse(history.lives()));
}

/// The boxes are read from the metamodel, the kinds of the structure another of the structure may be declared inside,
/// and the enum, which the viewer draws as a card though it holds its values as a field. A deployment holds what it
/// contains (DS-950), so it is one.
TEST_F(TestHistory, ItsBoxesAreTheMetamodelsHoldersAndTheEnum) {
  const drift::ds::api::History history(metamodel);
  auto kinds = history.boxKinds();
  std::sort(kinds.begin(), kinds.end());
  EXPECT_EQ(kinds, (std::vector<std::string>{"class", "deployment", "enum", "interface", "module", "package"}));
}

}  // namespace
