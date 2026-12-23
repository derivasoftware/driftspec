// @verifies VER-00074-1
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/export/JsonExport.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The exported document carries the metamodel its model is written in (REQ-00068-1),
/// over the design of ds: a reader learns every kind and relation it meets from the document.
class TestExportMetamodel : public ::testing::Test {
 protected:
  nlohmann::json doc;

  void SetUp() override {
    const drift::ds::model::Metamodel metamodel;
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/design")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    drift::core::emit::JsonSink sink(false, true);
    drift::ds::exporter::JsonExport(metamodel).render(model, sink);
    doc = nlohmann::json::parse(sink.result());
  }
};

TEST_F(TestExportMetamodel, EveryKindAndRelationOfTheDocumentIsInItsMetamodel) {
  std::set<std::string> kinds, relations;
  for (const auto& k : doc["metamodel"]["kinds"]) kinds.insert(k["kind"].get<std::string>());
  for (const auto& r : doc["metamodel"]["relations"]) relations.insert(r["kind"].get<std::string>());
  ASSERT_FALSE(doc["entities"].empty());
  for (const auto& e : doc["entities"]) EXPECT_TRUE(kinds.count(e["kind"].get<std::string>())) << e["id"];
  for (const auto& r : doc["relations"]) EXPECT_TRUE(relations.count(r["kind"].get<std::string>())) << r["kind"];
}

TEST_F(TestExportMetamodel, EachFieldSaysItsTypeAndWhoSetsIt) {
  for (const auto& k : doc["metamodel"]["kinds"]) {
    if (k["kind"] != "requirement") continue;
    ASSERT_FALSE(k["fields"].empty());
    EXPECT_EQ(k["fields"][0]["name"], "title");
    EXPECT_EQ(k["fields"][0]["type"], "text");
    EXPECT_EQ(k["fields"][0]["source"], "written");
    return;
  }
  FAIL() << "no requirement in the metamodel";
}

/// DS-1094: the metamodel says which relations ds makes from what is written (derived) and which kinds know their
/// children by their place (ordered), as its facts declare them; contains is written, by nesting.
// @verifies VER-01498-1
TEST_F(TestExportMetamodel, SaysWhichRelationsDsMakesAndWhichKindsKeepTheirChildrensOrder) {
  std::set<std::string> derived, written, ordered;
  for (const auto& r : doc["metamodel"]["relations"]) (r["derived"].get<bool>() ? derived : written).insert(r["kind"].get<std::string>());
  for (const auto& k : doc["metamodel"]["kinds"])
    if (k["ordered"].get<bool>()) ordered.insert(k["kind"].get<std::string>());
  EXPECT_EQ(derived, (std::set<std::string>{"calls", "couples-structural", "couples-transient", "does", "expands-to", "on", "sends"}));
  EXPECT_TRUE(written.count("contains"));
  EXPECT_EQ(ordered, (std::set<std::string>{"diagram", "frame", "sequence"}));
}

}  // namespace
