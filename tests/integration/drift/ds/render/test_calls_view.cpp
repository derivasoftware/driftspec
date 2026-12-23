// @verifies VER-00404-2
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

/// The calls diagram (DS-674) of inih: who calls whom among its functions.
class TestCallsView : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  nlohmann::json doc;

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/inih")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    doc = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:CALLS_ini"));
  }

  const nlohmann::json* node(const std::string& name) const {
    for (const auto& n : doc["nodes"])
      if (n["id"] == "inih@ini::" + name) return &n;
    return nullptr;
  }

  int edges(const std::string& from, const std::string& to, const std::string& kind) const {
    int n = 0;
    for (const auto& e : doc["edges"]) n += e["from"] == "inih@ini::" + from && e["to"] == "inih@ini::" + to && e["kind"] == kind;
    return n;
  }
};

TEST_F(TestCallsView, ADocumentOfItsKindWithABoxPerFunctionInItsModule) {
  EXPECT_EQ(doc["kind"], "calls");
  int functions = 0;
  for (const auto& n : doc["nodes"]) functions += n.value("classifier", "") == "function";
  EXPECT_EQ(functions, 10);
  ASSERT_NE(node("ini_parse"), nullptr);
  EXPECT_EQ((*node("ini_parse"))["parent"], "inih@ini");
}

TEST_F(TestCallsView, AnArrowFromEachCallerToEachFunctionItCallsOnce) {
  EXPECT_EQ(edges("ini_parse", "ini_parse_file", "call"), 1);
  EXPECT_EQ(edges("ini_parse_file", "ini_parse_stream", "call"), 1);
  EXPECT_EQ(edges("ini_parse_string_length", "ini_parse_stream", "call"), 1);
  EXPECT_EQ(edges("ini_parse_stream", "ini_strncpy0", "call"), 1);  // called twice, one arrow
  EXPECT_EQ(edges("ini_parse_stream", "ini_find_chars_or_comment", "call"), 1);
}

TEST_F(TestCallsView, ACallThroughAParameterIsDashedToItsContractAndNamesIt) {
  EXPECT_EQ(edges("ini_parse_stream", "ini_handler", "dependency"), 1);
  EXPECT_EQ(edges("ini_parse_stream", "ini_reader", "dependency"), 1);
  for (const auto& e : doc["edges"])
    if (e["to"] == "inih@ini::ini_handler") EXPECT_EQ(e["label"], "handler");
}

TEST_F(TestCallsView, WhatTheDesignDoesNotDeclareIsListedInTheCallersBox) {
  const auto* parse = node("ini_parse");
  ASSERT_NE(parse, nullptr);
  ASSERT_TRUE(parse->contains("sections"));
  EXPECT_EQ((*parse)["sections"].back()[0], "calls fopen, fclose");
  for (const auto& n : doc["nodes"]) EXPECT_NE(n["label"], "fopen");  // never a box
}

TEST_F(TestCallsView, AFunctionReadsByItsNameAndSaysItsSignatureWhenPointedAt) {
  const auto* stream = node("ini_parse_stream");
  ASSERT_NE(stream, nullptr);
  EXPECT_EQ((*stream)["label"], "ini_parse_stream");
  EXPECT_EQ((*stream)["title"].get<std::string>().rfind("+ ini_parse_stream(reader: ini_reader", 0), 0u);
  EXPECT_EQ((*node("ini_lskip"))["stereotype"], "private");
}

TEST_F(TestCallsView, AFunctionPassedAsAnArgumentIsDrawnUsedByTheCallerThatPassesIt) {
  EXPECT_EQ(edges("ini_parse_string_length", "ini_reader_string", "dependency"), 1);
  for (const auto& e : doc["edges"])
    if (e["to"] == "inih@ini::ini_reader_string") EXPECT_EQ(e["label"], "passes as reader");
}

}  // namespace
