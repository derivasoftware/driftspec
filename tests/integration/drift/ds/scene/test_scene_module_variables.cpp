// @verifies VER-00981-1
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// The viewer draws a module's variables in one box inside it (REQ-00981-1, DS-26, DS-983): a unit named after the
/// module, «variables», one row per variable in the order they are written; a module with none has no such box.
class TestSceneModuleVariables : public ::testing::Test {
 protected:
  /// The scene of a design written as text.
  void build(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("v.ds", text);
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    doc = drift::ds::scene::Scene(model, metamodel).build();
  }
  /// The node of that identity, or none.
  const drift::core::scene::Node* node(const std::string& id) const {
    for (const auto& n : doc.nodes)
      if (n.id == id) return &n;
    return nullptr;
  }
  /// The labels of the rows drawn inside a node, in the order the scene gives them.
  std::vector<std::string> rows(const std::string& parent) const {
    std::vector<std::string> out;
    for (const auto& n : doc.nodes)
      if (n.parent == parent && n.kind == "row") out.push_back(n.label);
    return out;
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::scene::SceneDocument doc;
};

TEST_F(TestSceneModuleVariables, AModuleWithTwoVariablesHasOneVariablesBoxWithTwoRowsAsWritten) {
  build(
      "package p {\n"
      "  module m {\n"
      "    - limit: int = 3\n"
      "    function run() -> void\n"
      "    + NAMES: list[str] = None\n"
      "  }\n"
      "}\n");
  const drift::core::scene::Node* box = node("p@m#variables");
  ASSERT_NE(box, nullptr);
  EXPECT_EQ(box->kind, "unit");
  EXPECT_EQ(box->parent, "p@m");
  EXPECT_EQ(box->label, "m");
  EXPECT_EQ(box->stereotype, "variables");
  EXPECT_EQ(rows("p@m#variables"), (std::vector<std::string>{"- limit: int", "+ NAMES: list[str]"}));
  int boxes = 0;
  for (const auto& n : doc.nodes) boxes += n.stereotype == "variables";
  EXPECT_EQ(boxes, 1);
}

TEST_F(TestSceneModuleVariables, AModuleWithNoVariablesHasNoSuchBox) {
  build(
      "package p {\n"
      "  module m {\n"
      "    function run() -> void\n"
      "  }\n"
      "}\n");
  ASSERT_NE(node("p@m"), nullptr);
  EXPECT_EQ(node("p@m#variables"), nullptr);
  for (const auto& n : doc.nodes) EXPECT_NE(n.stereotype, "variables") << n.id;
}

}  // namespace
