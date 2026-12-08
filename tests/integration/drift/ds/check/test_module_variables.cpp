#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/ClassProjector.hpp"

namespace {

/// A module's variables, written as a class's attributes are (REQ-00981-1, DS-26): the module's attributes, drawn in
/// one box inside it.
class TestModuleVariables : public ::testing::Test {
 protected:
  /// The module project of the package iris, with this body, bound and checked; `after` follows the package.
  void read(const std::string& body, const std::string& after = "") {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("a.ds", "package iris {\n  module project {\n" + body + "\n  }\n}\n" + after);
    ASSERT_FALSE(file.hasSyntaxErrors) << body << ": " << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  int count(const std::string& code) const {
    int n = 0;
    for (const auto& f : model.findings()) n += f.code == code;
    return n;
  }

  bool related(const std::string& kind, const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().all())
      if (r.kind == kind && r.from == from && r.to == to) return true;
    return false;
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestModuleVariables, AVariableIsTheModulesAttribute) {
  read(
      "    + PROCESS_STATES: tuple[tuple[str, str], ...] = None\n"
      "    - limit: int = 3\n"
      "    function run() -> int");
  const drift::ds::model::Entity* states = model.find("iris@project::PROCESS_STATES");
  ASSERT_NE(states, nullptr);
  EXPECT_EQ(states->kind, drift::ds::model::Kind::Attribute);
  EXPECT_EQ(states->field("default"), "None");
  EXPECT_EQ(states->field("visibility"), "+");
  const drift::ds::model::Entity* limit = model.find("iris@project::limit");
  ASSERT_NE(limit, nullptr);
  EXPECT_EQ(limit->field("type"), "int");
  EXPECT_EQ(limit->field("visibility"), "-");
  EXPECT_TRUE(related("contains", "iris@project", "iris@project::limit"));
  EXPECT_EQ(model.findings().size(), 0u);
}

TEST_F(TestModuleVariables, ItsTypeResolvesInTheModule) {
  read(
      "    class Cache {\n    }\n"
      "    + cache: Cache");
  EXPECT_EQ(model.findings().size(), 0u);
  EXPECT_TRUE(related("owns", "iris@project::cache", "iris@project::Cache"));  // as a class's attribute owns its type
}

TEST_F(TestModuleVariables, AVariableNamedLikeAFunctionIsADuplicate) {
  read(
      "    + run: int\n"
      "    function run() -> int");
  EXPECT_EQ(count("E-DUPLICATE-IDENTITY"), 1);
}

TEST_F(TestModuleVariables, AClassDiagramDrawsTheVariablesInOneBox) {
  read(
      "    + PROCESS_STATES: tuple[str, ...]\n"
      "    - limit: int = 3\n"
      "    function run() -> int",
      "diagram CL_Project {\n  kind: class\n  include: iris@project::run\n}\n");
  const drift::core::render::IrDocument body =
      drift::ds::render::ClassProjector(model, metamodel).project(*model.find("diagram:CL_Project"));
  const drift::core::render::IrNode* box = nullptr;
  for (const auto& n : body.nodes)
    if (n.id == "iris@project#variables") box = &n;
  ASSERT_NE(box, nullptr);
  EXPECT_EQ(box->stereotype, "variables");
  EXPECT_EQ(box->parent, "iris@project");
  ASSERT_EQ(box->sections.size(), 1u);
  EXPECT_EQ(box->sections[0].size(), 2u);
}

TEST_F(TestModuleVariables, AModuleWithNoVariablesDrawsNoSuchBox) {
  read("    function run() -> int", "diagram CL_Project {\n  kind: class\n  include: iris@project::run\n}\n");
  const drift::core::render::IrDocument body =
      drift::ds::render::ClassProjector(model, metamodel).project(*model.find("diagram:CL_Project"));
  for (const auto& n : body.nodes) EXPECT_NE(n.id, "iris@project#variables");
}

}  // namespace
