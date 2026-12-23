// @verifies VER-00006-2
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// A diagram is a projection of the model onto render-IR: selection, members, edges.
class TestIrExport : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/static")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  nlohmann::json render(const std::string& diagram) {
    return nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + diagram));
  }

  static const nlohmann::json* node(const nlohmann::json& doc, const std::string& id) {
    for (const auto& n : doc["nodes"]) {
      if (n["id"] == id) return &n;
    }
    return nullptr;
  }

  static int edges(const nlohmann::json& doc, const std::string& kind) {
    int n = 0;
    for (const auto& e : doc["edges"]) n += e["kind"] == kind ? 1 : 0;
    return n;
  }
};

// @verifies VER-00006-2
// @verifies VER-00036-1
TEST_F(TestIrExport, ListsTheDeclaredDiagrams) {
  const auto ids = drift::ds::render::IrExport(model, metamodel).diagrams();
  EXPECT_EQ(ids.size(), 5u);
  EXPECT_EQ(ids[0], "diagram:CL_Around_Model");  // alphabetical
}

// @verifies VER-00006-2
// @verifies VER-00036-1
TEST_F(TestIrExport, IncludeSelectsAndTheModuleBecomesAContainer) {
  const auto doc = render("CL_Model");
  EXPECT_EQ(doc["ir"], 1);
  ASSERT_NE(node(doc, "ds@ds"), nullptr);
  EXPECT_EQ((*node(doc, "ds@ds"))["kind"], "container");
  ASSERT_NE(node(doc, "ds@ds::Model"), nullptr);
  EXPECT_EQ((*node(doc, "ds@ds::Model"))["parent"], "ds@ds");
  EXPECT_EQ(node(doc, "ds@ds::Vector"), nullptr);  // not included
  EXPECT_EQ(node(doc, "ds@ds::Cache"), nullptr);   // expected nodes are never drawn
}

TEST_F(TestIrExport, DerivedStereotypesAndMembersArePrinted) {
  const auto doc = render("CL_Model");
  const nlohmann::json& check = *node(doc, "ds@ds::Check");
  EXPECT_EQ(check["classifier"], "class");  // every method abstract: an abstract class, never an interface (DS-301)
  EXPECT_EQ(check["abstract"], true);
  EXPECT_EQ(check["stereotype"], "abstract");
  EXPECT_EQ(check["sectionKinds"], nlohmann::json({"methods"}));
  EXPECT_EQ(check["sections"][0][0], "+ abstract name() -> std::string");
  const nlohmann::json& location = *node(doc, "ds@ds::Location");
  EXPECT_EQ(location["stereotype"], "value, equatable, ordered, printable");
  EXPECT_EQ(location["sections"][0][2], "+ column: int = 0");  // source order
}

TEST_F(TestIrExport, TheDiagramReadsARelationAsTheViewerDoes) {
  // the same relation in the scene the viewer draws and in the diagram: one reading (DS-118)
  std::string viewer;
  for (const auto& l : drift::ds::scene::Scene(model, metamodel).build().links)
    if (l.from == "ds@ds::ScopedCheck" && l.to == "ds@ds::Check") viewer = l.kind;
  EXPECT_EQ(viewer, "inherits");
  std::string diagram;
  const auto doc = render("CL_Model");
  for (const auto& e : doc["edges"])
    if (e["from"] == "ds@ds::ScopedCheck" && e["to"] == "ds@ds::Check") diagram = e["kind"];
  EXPECT_EQ(diagram, "inheritance");
}

TEST_F(TestIrExport, EdgesAreLiftedFromMembersToClasses) {
  const auto doc = render("CL_Model");
  EXPECT_EQ(edges(doc, "realization"), 0);  // ScopedCheck -> Check: inheriting is drawn as written (DS-301)
  EXPECT_EQ(edges(doc, "inheritance"), 1);
  EXPECT_EQ(edges(doc, "composition"), 1);  // Finding owns Location, labelled with name and multiplicity
  EXPECT_EQ(edges(doc, "attachment"), 1);   // the note of Finding
  bool labelled = false;
  for (const auto& e : doc["edges"]) labelled |= e["kind"] == "composition" && e["label"] == "location 1";
  EXPECT_TRUE(labelled);
}

// @verifies VER-00006-2
// @verifies VER-00021-4
TEST_F(TestIrExport, AnEnumIsAValueSoItIsAssociatedNotOwned) {
  const auto doc = render("CL_Values");
  EXPECT_EQ((*node(doc, "ds@ds::Severity"))["classifier"], "enum");
  EXPECT_EQ(edges(doc, "association"), 1);
  EXPECT_EQ(edges(doc, "composition"), 1);
  EXPECT_EQ(node(doc, "ds@ds::Finding")->count("stereotype"), 0u);                            // nothing shown beyond members
  EXPECT_EQ((*node(doc, "ds@ds::Finding"))["sectionKinds"], nlohmann::json({"attributes"}));  // hide: methods
}

}  // namespace

namespace {

/// The diff that marked what a change added, removed or renamed was removed before the first release (DS-277, DS-856):
/// a class or a requirement that writes change: is warned of (W-FIELD-UNKNOWN) and drawn as any other.
// @verifies VER-00873-1
TEST(TestIrExportWithoutDiff, AChangeFieldMarksNothing) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds",
                               "package p {\n  module m {\n    requirement REQ-00001-1 {\n      title: A shall be\n"
                               "      change: added\n    }\n    class A {\n      change: removed\n      @requirement REQ-00001-1\n"
                               "    }\n  }\n}\ndiagram CL_P {\n  kind: class\n  include: p@m::*\n}\n"
                               "diagram REQ_P {\n  kind: requirement\n  include: p@*\n}\n"));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  for (const char* diagram : {"diagram:CL_P", "diagram:REQ_P"}) {
    const auto doc = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), diagram));
    ASSERT_FALSE(doc["nodes"].empty()) << diagram;
    for (const auto& node : doc["nodes"]) {
      EXPECT_FALSE(node.contains("refs") && node["refs"].contains("change")) << diagram << " " << node["id"];
    }
  }
}

}  // namespace
