// @verifies VER-00406-1
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// The callers diagram (DS-677) of inih's ini_strncpy0, as an inverted tree and as stacks.
class TestCallersView : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/inih")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  nlohmann::json diagram(const std::string& name) {
    return nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + name));
  }
};

TEST_F(TestCallersView, TheTreeHasABoxPerFunctionThatReachesItAndSaysEachRole) {
  const auto doc = diagram("CALLERS_strncpy0");
  EXPECT_EQ(doc["kind"], "callers");
  EXPECT_EQ(doc["nodes"].size(), 6u);  // the target, ini_parse_stream, the two in between, the two entries
  for (const auto& n : doc["nodes"]) {
    if (n["label"] == "ini_strncpy0") EXPECT_EQ(n["stereotype"], "target");
    if (n["label"] == "ini_parse") EXPECT_EQ(n["stereotype"], "entry");
    if (n["label"] == "ini_parse_file") EXPECT_EQ(n["stereotype"], "public");
  }
}

TEST_F(TestCallersView, TheTreeSaysEveryPlaceACallSitsOnOneArrow) {
  const auto doc = diagram("CALLERS_strncpy0");
  int into = 0;
  for (const auto& e : doc["edges"])
    if (e["to"] == "inih@ini::ini_strncpy0") {
      ++into;
      EXPECT_EQ(e["label"], "⟳ [section] | ⟳ [pair]");
      EXPECT_EQ(e["kind"], "call");
    }
  EXPECT_EQ(into, 1);
}

TEST_F(TestCallersView, StacksAreOneColumnEachFromTheFunctionToItsEntry) {
  const auto doc = diagram("STACKS_strncpy0");
  int columns = 0, frames = 0;
  for (const auto& n : doc["nodes"]) {
    columns += n["kind"] == "container";
    frames += n["kind"] == "box";
  }
  EXPECT_EQ(columns, 4);
  EXPECT_EQ(frames, 16);
  for (const auto& n : doc["nodes"])
    if (n["id"] == "inih@ini::ini_parse_stream|stack 1/1") EXPECT_EQ(n["sections"][0][0], "calls #0 ⟳ [section]");
  for (const auto& e : doc["edges"]) EXPECT_EQ(e["kind"], "frame");
}

TEST_F(TestCallersView, AFunctionHandedInAsAnArgumentIsReachedThroughTheCallThatHandsItIn) {
  const auto doc = diagram("STACKS_reader_string");
  int stacks = 0;
  bool handed = false;
  for (const auto& n : doc["nodes"]) {
    stacks += n["kind"] == "container";
    if (n.value("label", "") == "#1 ini_parse_stream") handed = n["sections"][0][0] == "calls #0 via reader · ⟳";
    EXPECT_NE(n.value("label", ""), "#2 ini_parse_file");  // it hands in fgets, not ini_reader_string
  }
  EXPECT_EQ(stacks, 1);  // through ini_parse_string_length only
  EXPECT_TRUE(handed);
}

TEST_F(TestCallersView, AFrameIsNamedByItsFunctionBeforeTheBarSoAViewerLightsItInEveryStack) {
  const auto doc = diagram("STACKS_strncpy0");
  int lit = 0;
  for (const auto& n : doc["nodes"]) lit += n["id"].get<std::string>().rfind("inih@ini::ini_parse_stream|", 0) == 0;
  EXPECT_EQ(lit, 4);  // one frame in each of the four stacks
}

}  // namespace
