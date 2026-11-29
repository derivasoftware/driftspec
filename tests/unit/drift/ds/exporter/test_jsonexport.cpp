#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "drift/core/emit/JsonSink.hpp"
#include "drift/ds/export/JsonExport.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

/// The model as JSON: entities, relations and findings, each located (REQ-00005-1).
class TestJsonExport : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::ds::model::Entity e;
    e.kind = drift::ds::model::Kind::Class;
    e.id = "p@m::A";
    e.name = "A";
    e.scope = "p@m";
    e.fields["title"] = "t";
    e.flags.push_back("abstract");
    e.location = {"a.ds", 3, 5};
    model.declare(e);
    model.relate({"uses", "p@m::A", "p@m::B", {"a.ds", 4, 1}, "*"});
    model.report({"W-REF-UNDECLARED", drift::ds::model::Severity::warning, "B is declared nowhere", {"a.ds", 4, 1}});
  }

  /// The model exported into a checked sink, indented or compact (DS-397).
  std::string exported(bool pretty = true) const {
    drift::core::emit::JsonSink sink(pretty, true);
    drift::ds::exporter::JsonExport(metamodel).render(model, sink);
    return sink.result();
  }
};

TEST_F(TestJsonExport, TheThreeArraysWithTheirFields) {
  const auto doc = nlohmann::json::parse(exported());
  ASSERT_EQ(doc["entities"].size(), 1u);
  const auto& e = doc["entities"][0];
  EXPECT_EQ(e["id"], "p@m::A");
  EXPECT_EQ(e["kind"], "class");
  EXPECT_EQ(e["scope"], "p@m");
  EXPECT_EQ(e["fields"]["title"], "t");
  EXPECT_EQ(e["flags"][0], "abstract");
  EXPECT_EQ(e["location"]["line"], 3);
  EXPECT_FALSE(e["expected"]);
  const auto& r = doc["relations"][0];
  EXPECT_EQ(r["kind"], "uses");
  EXPECT_EQ(r["multiplicity"], "*");
  const auto& f = doc["findings"][0];
  EXPECT_EQ(f["code"], "W-REF-UNDECLARED");
  EXPECT_EQ(f["location"]["file"], "a.ds");
}

TEST_F(TestJsonExport, WhatBreaksEachRuleTravelsStructured) {
  model.breach("p@m::r", {{{"c", "p@m::A"}}, {{"x", "p@m::B"}}, {"a.ds", 3, 5}});
  const auto doc = nlohmann::json::parse(exported());
  const auto& b = doc["breaches"]["p@m::r"][0];
  EXPECT_EQ(b["bindings"][0][0], "c");
  EXPECT_EQ(b["bindings"][0][1], "p@m::A");
  EXPECT_EQ(b["witness"][0][1], "p@m::B");
  EXPECT_EQ(b["location"]["line"], 3);
}

TEST_F(TestJsonExport, CarriesTheMetamodelTheModelIsWrittenIn) {
  const auto doc = nlohmann::json::parse(exported());
  const auto& meta = doc["metamodel"];
  bool requirement = false, verifies = false;
  for (const auto& k : meta["kinds"]) {
    if (k["kind"] != "requirement") continue;
    requirement = true;
    EXPECT_EQ(k["fields"][0]["name"], "title");
    EXPECT_EQ(k["fields"][0]["source"], "written");
    EXPECT_EQ(k["fields"][0]["type"], "text");
  }
  for (const auto& r : meta["relations"]) {
    if (r["kind"] == "contains") {  // contains is given as the pairs it may join
      EXPECT_FALSE(r["pairs"].empty());
    }
    if (r["kind"] != "verifies") continue;
    verifies = true;
    EXPECT_EQ(r["from"][0], "verification");
    EXPECT_EQ(r["to"].size(), 2u);
  }
  EXPECT_TRUE(requirement);
  EXPECT_TRUE(verifies);
}

TEST_F(TestJsonExport, SaysTheVersionThatWroteItAndTheShapeOfTheDocument) {
  const auto doc = nlohmann::json::parse(exported(false));
  EXPECT_EQ(doc["version"], metamodel.version());
  EXPECT_EQ(doc["format"], 1);
}

TEST_F(TestJsonExport, CompactOnRequest) {
  const std::string pretty = exported(true);
  const std::string compact = exported(false);
  EXPECT_NE(pretty.find('\n'), std::string::npos);
  EXPECT_EQ(compact.find('\n'), std::string::npos);
  EXPECT_EQ(nlohmann::json::parse(pretty), nlohmann::json::parse(compact));
}

}  // namespace
