#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "drift/ds/api/History.hpp"
#include "drift/ds/api/LineStep.hpp"
#include "drift/ds/api/Workspace.hpp"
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

/// A version is read over a workspace read before, so that the files it shares with it are not parsed again
/// (DS-1247): each step of a long line is the step two versions read alone would make, whatever the workspace held,
/// a file changed, added or removed, a version two back, one that did not read.
TEST_F(TestHistory, AVersionReadOverAnotherIsTheStepItWouldBeReadAlone) {
  const std::string pkg = "package shop {\n  module store {\n";
  const drift::ds::api::Files v0{{"design/shop.ds", pkg + "    class Cart {\n    }\n  }\n}\n"},
                                 {"design/till.ds", "package shop {\n  module till {\n    class Till {\n    }\n  }\n}\n"}};
  const drift::ds::api::Files v1{{"design/shop.ds", pkg + "    class Cart {\n    }\n    class Basket {\n    }\n  }\n}\n"},
                                 {"design/till.ds", "package shop {\n  module till {\n    class Till {\n    }\n  }\n}\n"},
                                 {"design/pay.ds", "package shop {\n  module pay {\n    class Pay {\n    }\n  }\n}\n"}};
  const drift::ds::api::Files broken{{"design/shop.ds", pkg}};
  const drift::ds::api::Files v3{
      {"design/shop.ds", pkg + "    class Cart {\n    }\n    class Basket {\n    }\n  }\n}\n"},
      {"design/pay.ds", "package shop {\n  module pay {\n    class Pay {\n      - amount: int\n    }\n  }\n}\n"}};
  drift::ds::api::History line(metamodel, 1, true);
  line.add("r0", "first", "a", "2026-12-01", v0, {"design"});
  line.add("r1", "basket, pay", "a", "2026-12-02", v1, {"design"});
  EXPECT_EQ(drift::ds::api::LeftOut::Unread, line.add("r2", "broken", "a", "2026-12-03", broken, {"design"}));
  line.add("r3", "no till", "a", "2026-12-04", v3, {"design"});
  line.add("r4", "back", "a", "2026-12-05", v0, {"design"});
  ASSERT_EQ(line.lineSteps().size(), 3u);
  const auto alone = [&](const char* was, const drift::ds::api::Files& before, const char* r, const char* title, const char* date,
                         const drift::ds::api::Files& after) {
    drift::ds::api::History two(metamodel, 1, true);  // both read fresh: nothing read before either
    two.add(was, "", "a", "", before, {"design"});
    two.add(r, title, "a", date, after, {"design"});
    return two.lineSteps().at(0);
  };
  EXPECT_EQ(line.lineSteps()[0], alone("r0", v0, "r1", "basket, pay", "2026-12-02", v1));
  EXPECT_EQ(line.lineSteps()[1], alone("r1", v1, "r3", "no till", "2026-12-04", v3));
  EXPECT_EQ(line.lineSteps()[2], alone("r3", v3, "r4", "back", "2026-12-05", v0));
}

/// A file a version no longer holds is dropped by the workspace read over one that held it, and read again when a later
/// version holds it once more (DS-1247): after each version the workspace holds that version's entities, as many as
/// the same files read fresh, and nothing of the file it lost.
TEST_F(TestHistory, AFileRemovedIsDroppedByTheWorkspaceReadOverItAndReadAgainWhenItComesBack) {
  const std::string pkg = "package shop {\n  module store {\n";
  const std::string cart = pkg + "    class Cart {\n    }\n  }\n}\n";
  const std::string basket = pkg + "    class Cart {\n    }\n    class Basket {\n    }\n  }\n}\n";
  const std::string till = "package shop {\n  module till {\n    class Till {\n    }\n  }\n}\n";
  // with the line, versions are read over two workspaces in turn: v2 over v0's, v3 over v1's, v4 over v2's
  const std::vector<drift::ds::api::Files> versions{
      {{"design/shop.ds", cart}, {"design/till.ds", till}},
      {{"design/shop.ds", basket}, {"design/till.ds", till}},
      {{"design/shop.ds", basket}},                           // till.ds removed, read over v0's workspace, which held it
      {{"design/shop.ds", cart}},                             // read over v1's workspace, which held it too
      {{"design/shop.ds", cart}, {"design/till.ds", till}}};  // back, read over v2's workspace, which did not
  drift::ds::api::History line(metamodel, 1, true);
  for (std::size_t k = 0; k < versions.size(); ++k)
    ASSERT_EQ(drift::ds::api::LeftOut::No, line.add("r" + std::to_string(k), "v" + std::to_string(k), "a",
                                                    "2026-12-0" + std::to_string(k + 1), versions[k], {"design"}));
  const auto fresh = [&](const drift::ds::api::Files& files) {
    return static_cast<std::int64_t>(
        drift::ds::api::Workspace::madeFor(metamodel, files, drift::ds::api::Output::Model, "", 1, "design", "", {"design"}).entityCount());
  };
  const auto index = nlohmann::json::parse(line.lineIndex());
  ASSERT_EQ(index["entries"].size(), 4u);
  for (std::size_t k = 1; k < versions.size(); ++k) EXPECT_EQ(index["entries"][k - 1]["entities"][1], fresh(versions[k])) << "v" << k;
  const auto changeOf = [&](std::size_t step, const std::string& key) -> std::string {
    const nlohmann::json parsed = nlohmann::json::parse(line.lineSteps().at(step));  // kept: a range-for over a temporary's
    for (const nlohmann::json& item : parsed["items"])                               // items walks one already gone
      if (item["key"] == key) return item["change"];
    return "";
  };
  EXPECT_EQ(changeOf(1, "shop@till::Till"), "removed");                        // v1 -> v2
  const nlohmann::json third = nlohmann::json::parse(line.lineSteps().at(2));  // v2 -> v3: nothing of it
  for (const nlohmann::json& item : third["items"])
    EXPECT_EQ(item["key"].get<std::string>().find("till"), std::string::npos) << item["key"];
  EXPECT_EQ(changeOf(3, "shop@till::Till"), "added");  // v3 -> v4
}

/// A line keeps each version's facts, print and hints from one step to the next instead of making them again
/// (DS-1246): each step is the one the two versions' workspaces make, overlaid afresh, even when a version equal to the
/// last or one that does not read comes between.
TEST_F(TestHistory, AStepIsWhatTheTwoVersionsMakeOverlaidAfresh) {
  const auto files = [](const std::string& classes) { return shop(classes); };
  const std::string cart = "    class Cart {\n    }\n", till = "    class Till {\n    }\n", pay = "    class Pay {\n    }\n";
  drift::ds::api::History line(metamodel, 1, true);
  line.add("r0", "first", "a", "2026-12-01", files(cart), {"design"});
  line.add("r1", "a till", "a", "2026-12-02", files(cart + till), {"design"});
  EXPECT_EQ(drift::ds::api::LeftOut::Same, line.add("r2", "same", "a", "2026-12-03", files(cart + till), {"design"}));
  EXPECT_EQ(drift::ds::api::LeftOut::Unread,
            line.add("r3", "broken", "a", "2026-12-04", {{"design/shop.ds", "package shop {\n"}}, {"design"}));
  line.add("r4", "cart to pay", "a", "2026-12-05", files(till + pay), {"design"});
  ASSERT_EQ(line.lineSteps().size(), 2u);
  const auto afresh = [&](const std::string& was, const std::string& before, const drift::ds::api::Tick& tick, const std::string& after) {
    const auto a =
        drift::ds::api::Workspace::madeFor(metamodel, files(before), drift::ds::api::Output::Model, "", 1, "design", "", {"design"});
    const auto b =
        drift::ds::api::Workspace::madeFor(metamodel, files(after), drift::ds::api::Output::Model, "", 1, "design", "", {"design"});
    const auto overlay = b.overlayFrom(a, was, tick.revision);  // kept: a LineStep reads the overlay it is lent
    const drift::ds::api::LineStep step(a, b, overlay, line.boxKinds());
    return step.json(tick);
  };
  EXPECT_EQ(line.lineSteps()[0], afresh("r0", cart, {"r1", "a till", "a", "2026-12-02", 0, "", ""}, cart + till));
  EXPECT_EQ(line.lineSteps()[1], afresh("r1", cart + till, {"r4", "cart to pay", "a", "2026-12-05", 0, "", ""}, till + pay));
}

/// A version written with a construct the grammar has retired reads without it and is a step marked so; one that does
/// not read for another reason is still left out, said why (DS-1154).
TEST_F(TestHistory, AVersionWithARetiredConstructReadsWithoutItMarked) {
  drift::ds::api::History history(metamodel, 1, true);
  const std::string old = "  extern module std {\n    class string\n  }\n";
  EXPECT_EQ(drift::ds::api::LeftOut::No, history.add("r0", "old", "a", "2026-11-01", shop(old + "    class Cart {\n    }\n"), {"design"}));
  EXPECT_EQ(history.read(), "without extern (DS-18)");
  EXPECT_EQ(drift::ds::api::LeftOut::No,
            history.add("r1", "a till", "a", "2026-12-01", shop("    class Cart {\n    }\n    class Till {\n    }\n"), {"design"}));
  EXPECT_EQ(history.read(), "");
  EXPECT_EQ(drift::ds::api::LeftOut::Unread,
            history.add("r2", "broken", "a", "2026-12-02", {{"design/shop.ds", old + "package shop {\n"}}, {"design"}));
  EXPECT_EQ(history.read(), "");
  EXPECT_FALSE(history.why().empty());  // the first syntax error of the version as written
  const auto doc = nlohmann::json::parse(history.json());
  ASSERT_EQ(doc["ticks"].size(), 2u);
  EXPECT_EQ(doc["ticks"][0]["read"], "without extern (DS-18)");
  EXPECT_FALSE(doc["ticks"][1].contains("read"));  // read as written: nothing said
}

/// Two versions in a row written with a retired construct, its file unchanged between them and another file changed:
/// both read without it and are marked, the second on the verdict the first left for that file (DS-1248, REQ-01696-1).
TEST_F(TestHistory, AFileWrittenTheSameKeepsItsVerdictAndTheVersionIsMarkedAgain) {
  drift::ds::api::History history(metamodel, 1, false);
  const std::string old = "package std {\n  extern module names {\n    class string\n  }\n}\n";
  drift::ds::api::Files first = shop("    class Cart {\n    }\n");
  first["design/std.ds"] = old;
  EXPECT_EQ(drift::ds::api::LeftOut::No, history.add("r0", "old", "a", "2026-11-01", first, {"design"}));
  EXPECT_EQ(history.read(), "without extern (DS-18)");
  drift::ds::api::Files second = shop("    class Cart {\n    }\n    class Till {\n    }\n");
  second["design/std.ds"] = old;
  EXPECT_EQ(drift::ds::api::LeftOut::No, history.add("r1", "a till", "a", "2026-11-02", second, {"design"}));
  EXPECT_EQ(history.read(), "without extern (DS-18)");
  const auto doc = nlohmann::json::parse(history.json());
  ASSERT_EQ(doc["ticks"].size(), 2u);
  EXPECT_EQ(doc["ticks"][1]["read"], "without extern (DS-18)");
}

/// A line of prose that only looks like a retired construct is no construct: the version reads as written, marked with
/// nothing and its text whole, though the construct is taken out before a version is read (DS-1248, REQ-01696-1).
TEST_F(TestHistory, ProseThatOnlyLooksLikeARetiredConstructIsReadAsWritten) {
  drift::ds::api::History history(metamodel, 1, false);
  const std::string prose =
      "    requirement REQ-00001-1 {\n      title: the till\n      text:\n        once written as\n"
      "        extern module std {\n        }\n        and now text\n    }\n";
  EXPECT_EQ(drift::ds::api::LeftOut::No, history.add("r0", "prose", "a", "2026-11-01", shop(prose), {"design"}));
  EXPECT_EQ(history.read(), "");
  EXPECT_NE(history.last().at("design/shop.ds").find("extern module std {"), std::string::npos);  // as written
  const auto doc = nlohmann::json::parse(history.json());
  ASSERT_EQ(doc["ticks"].size(), 1u);
  EXPECT_FALSE(doc["ticks"][0].contains("read"));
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
