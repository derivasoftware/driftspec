// @verifies VER-00126-2
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

using Labels = std::vector<std::string>;

/// The scenario of a handler: its handler is a frame, and its attempt stops only where the model says it fails.
class TestHandlerDrawn : public ::testing::Test {
 protected:
  // the drawing of one diagram, loaded for that drawing alone as ds render loads it
  nlohmann::json drawn(const std::string& workFails, const std::string& saveFails, const std::string& asked) const {
    const std::string text =
        "package p {\n  module m {\n    class S {\n      + work() -> int" + workFails + "\n      + save() -> int" + saveFails +
        "\n      + tell() -> void\n    }\n    class H {\n      - s: S\n      + go() -> int\n    }\n    sequence H::go {\n      attempt {\n"
        "        self -> s.work() -> a\n        self -> s.save() -> b\n      } on Broken / broken {\n        self -> s.tell()\n        "
        "return -1\n      }\n"
        "      return b\n    }\n  }\n}\ndiagram D {\n  kind: sequence\n  include: p@m::H::go" +
        asked + "\n}\n";
    const auto ws = drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", text}}, drift::ds::api::Output::Drawing, "D");
    return nlohmann::json::parse(ws.render("D", "ir", 0));
  }
  static Labels labels(const nlohmann::json& ir) {
    Labels out;
    for (const auto& e : ir.at("edges")) out.push_back(e.at("label"));
    return out;
  }
  static std::set<std::string> frames(const nlohmann::json& ir) {
    std::set<std::string> out;
    for (const auto& n : ir.at("nodes"))
      if (n.at("kind") == "frame") out.insert(n.at("label"));
    return out;
  }
  const drift::ds::model::Metamodel metamodel;
};

TEST_F(TestHandlerDrawn, OneStepThatCanFailEndsTheAttemptThere) {
  const auto ir = drawn(" fails Broken", "", " / broken");
  EXPECT_EQ(labels(ir), (Labels{"go()", "work()", "fail Broken", "tell()", "return -1", "-1"}));  // save never happens
  EXPECT_TRUE(frames(ir).count("on Broken"));
}

TEST_F(TestHandlerDrawn, SeveralStepsThatCanFailAreAllDrawn) {
  const auto ir = drawn(" fails Broken", " fails Broken", " / broken");
  EXPECT_EQ(labels(ir), (Labels{"go()", "work()", "a", "save()", "b", "tell()", "return -1", "-1"}));
  EXPECT_TRUE(frames(ir).count("on Broken"));
}

TEST_F(TestHandlerDrawn, NoStepKnownToFailIsAllDrawn) {
  const auto ir = drawn("", "", " / broken");
  EXPECT_EQ(labels(ir), (Labels{"go()", "work()", "a", "save()", "b", "tell()", "return -1", "-1"}));
  EXPECT_TRUE(frames(ir).count("on Broken"));
}

TEST_F(TestHandlerDrawn, AStepThatFailsInALoopDropsNoneOfItsSteps) {
  const std::string text =
      "package p {\n  module m {\n    class S {\n      + work() -> int fails Broken\n      + save() -> int\n    }\n    class H {\n      - "
      "s: S\n"
      "      + go() -> int\n    }\n    sequence H::go {\n      attempt {\n        loop each item {\n          self -> s.work() -> a\n"
      "          self -> s.save() -> b\n        }\n      } on Broken / broken {\n        return -1\n      }\n      return 0\n    }\n  "
      "}\n}\n"
      "diagram D {\n  kind: sequence\n  include: p@m::H::go / broken\n}\n";
  const auto ws = drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", text}}, drift::ds::api::Output::Drawing, "D");
  const auto ir = nlohmann::json::parse(ws.render("D", "ir", 0));
  EXPECT_EQ(labels(ir), (Labels{"go()", "work()", "a", "save()", "b", "return -1", "-1"}));  // an earlier round saved
  EXPECT_TRUE(frames(ir).count("on Broken"));
}

TEST_F(TestHandlerDrawn, TheWholeBehaviourIsDrawnAsWritten) {
  EXPECT_EQ(labels(drawn(" fails Broken", "", "")), (Labels{"go()", "work()", "a", "save()", "b", "tell()", "return -1", "b"}));
}

}  // namespace
