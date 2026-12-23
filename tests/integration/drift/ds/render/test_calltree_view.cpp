// @verifies VER-00405-2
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

/// The call tree (DS-675) of inih's ini_parse, every level deep.
class TestCallTreeView : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  nlohmann::json doc;

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/inih")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    doc = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:CALLTREE_parse"));
  }

  int boxes(const std::string& label) const {
    int n = 0;
    for (const auto& node : doc["nodes"]) n += node["label"] == label;
    return n;
  }
};

TEST_F(TestCallTreeView, ABoxPerCallSoAFunctionCalledTwiceIsDrawnTwice) {
  EXPECT_EQ(doc["kind"], "calltree");
  EXPECT_EQ(boxes("ini_parse"), 1);
  EXPECT_EQ(boxes("ini_strncpy0"), 2);  // in [section] and in [pair]
  EXPECT_EQ(boxes("handler.call"), 2);
  EXPECT_EQ(doc["edges"].size(), doc["nodes"].size() - 1);  // a tree: every box but the root has its one call
}

TEST_F(TestCallTreeView, EachBoxSaysWhereItsCallSitsAndTheCallerSaysTheLoopOnce) {
  int pair = 0;
  for (const auto& n : doc["nodes"]) pair += n.contains("sections") && n["sections"][0][0] == "at ⟳ [pair]";
  EXPECT_EQ(pair, 3);                                                      // ini_find_chars_or_comment, ini_strncpy0, handler.call
  for (const auto& e : doc["edges"]) EXPECT_EQ(e.value("label", ""), "");  // nothing on the arrows to meet (DS-693)
  for (const auto& n : doc["nodes"])
    if (n["label"] == "ini_parse_stream") EXPECT_EQ(n["sections"][0][0], "⟳ each line the reader gives");
}

TEST_F(TestCallTreeView, ExitsAreSaidWhereTheyStartAndWhereTheyPassUp) {
  for (const auto& n : doc["nodes"]) {
    if (n["label"] != "ini_parse") continue;
    const auto& exits = n["sections"].back();
    EXPECT_EQ(exits[0], "✖ open-failed → return -1");
    EXPECT_EQ(exits[1], "↑ read-failed → return -3 (from ini_parse_file)");
  }
}

TEST_F(TestCallTreeView, WhatTheDesignDoesNotDeclareAndWhatIsHandedInSaySo) {
  for (const auto& n : doc["nodes"]) {
    if (n["label"] == "fopen") EXPECT_EQ(n["stereotype"], "not in the design");
    if (n["label"] == "reader.call") EXPECT_EQ(n["stereotype"], "through reader");
  }
}

}  // namespace
