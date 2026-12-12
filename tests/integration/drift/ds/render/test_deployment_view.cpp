#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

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

/// A deployment diagram draws the deployments it includes (DS-894 slice 4, DS-950 Q1): a box held by several
/// deployments drawn in each, a copy outside its home dashed with its home on hover, and the modules' relations lifted
/// onto the modules, their kinds kept, by §2.1 of the plan (Q7).
class TestDeploymentView : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds", text));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  nlohmann::json diagram(const std::string& name) {
    return nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + name));
  }

  static const nlohmann::json* node(const nlohmann::json& ir, const std::string& id) {
    for (const auto& n : ir["nodes"])
      if (n["id"] == id) return &n;
    return nullptr;
  }

  static std::vector<std::string> edges(const nlohmann::json& ir) {
    std::vector<std::string> out;
    for (const auto& e : ir["edges"])
      out.push_back(e["from"].get<std::string>() + " -> " + e["to"].get<std::string>() + " " + e["kind"].get<std::string>());
    return out;
  }

  static constexpr const char* kCore =
      "package core {\n"
      "  module memory {\n"
      "    class Region { }\n"
      "  }\n"
      "  module parse {\n"
      "    class Parser {\n"
      "      - refs region_: core@memory::Region\n"
      "    }\n"
      "  }\n"
      "  deployment libcore {\n"
      "    kind: library\n"
      "    @contains core@memory\n"
      "    @contains core@parse\n"
      "  }\n"
      "}\n"
      "package app {\n"
      "  module main {\n"
      "    class Cli {\n"
      "      - owns parser_: core@parse::Parser\n"
      "    }\n"
      "  }\n"
      "  deployment tool {\n"
      "    kind: executable\n"
      "    @contains app@main\n"
      "    @contains core@libcore\n"
      "  }\n"
      "  deployment browser {\n"
      "    kind: library\n"
      "    @contains core@memory\n"
      "  }\n"
      "}\n";
};

TEST_F(TestDeploymentView, ADeploymentIsDrawnAsAContainerWithItsKind) {
  load(std::string(kCore) + "diagram shipped {\n  kind: deployment\n  include: core@libcore\n}\n");
  const auto ir = diagram("shipped");
  const auto* lib = node(ir, "core@libcore");
  ASSERT_NE(lib, nullptr);
  EXPECT_EQ((*lib)["kind"], "container");
  EXPECT_EQ((*lib)["label"],
            "libcore \xC2\xAB"
            "library\xC2\xBB");
  // what it captures is drawn in it, under the path of the capture, and knows its home
  const auto* memory = node(ir, "core@libcore::memory");
  ASSERT_NE(memory, nullptr);
  EXPECT_EQ((*memory)["parent"], "core@libcore");
  EXPECT_EQ((*memory)["refs"]["home"], "core@memory");
}

TEST_F(TestDeploymentView, ACopyOutsideItsHomeIsDashedWithItsHomeOnHover) {
  load(std::string(kCore) + "diagram shipped {\n  kind: deployment\n  include: app@tool\n}\n");
  const auto ir = diagram("shipped");
  const auto* lib = node(ir, "app@tool::libcore");  // a deployment captured: outside its home too
  ASSERT_NE(lib, nullptr);
  EXPECT_EQ((*lib)["refs"]["home"], "core@libcore");  // data-ref-home: the drawing's stylesheet dashes its outline
  EXPECT_EQ((*lib)["title"], "core@libcore");         // its tooltip
  const auto* memory = node(ir, "app@tool::libcore::memory");
  ASSERT_NE(memory, nullptr);
  EXPECT_EQ((*memory)["title"], "core@memory");
  const auto* tool = node(ir, "app@tool");  // in its home: plain, no hover
  ASSERT_NE(tool, nullptr);
  EXPECT_FALSE(tool->contains("title"));
  EXPECT_FALSE(tool->contains("refs") && (*tool)["refs"].contains("home"));
}

TEST_F(TestDeploymentView, TheSameModuleIsDrawnInEveryDeploymentThatHoldsIt) {
  load(std::string(kCore) + "diagram shipped {\n  kind: deployment\n  include: app@tool, app@browser\n}\n");
  const auto ir = diagram("shipped");
  EXPECT_NE(node(ir, "app@tool::libcore::memory"), nullptr);  // in libcore, inside tool
  EXPECT_NE(node(ir, "app@browser::memory"), nullptr);
  ASSERT_NE(node(ir, "app@tool::libcore"), nullptr);
  EXPECT_EQ((*node(ir, "app@tool::libcore"))["parent"], "app@tool");
}

TEST_F(TestDeploymentView, ARelationIsDrawnOnceBetweenTheCopiesOneDeploymentHoldsWithItsKindKept) {
  load(std::string(kCore) + "diagram shipped {\n  kind: deployment\n  include: app@tool, app@browser\n}\n");
  const auto list = edges(diagram("shipped"));
  const std::set<std::string> drawn(list.begin(), list.end());
  EXPECT_EQ(list.size(), drawn.size());
  // the class relations, lifted onto their modules: owns stays composition, refs stays aggregation (§2.1)
  EXPECT_EQ(drawn, (std::set<std::string>{"app@tool::main -> app@tool::libcore::parse composition",
                                          "app@tool::libcore::parse -> app@tool::libcore::memory aggregation"}));
}

TEST_F(TestDeploymentView, AClassDiagramDrawsNoDeploymentAsOne) {
  load(std::string(kCore) + "diagram mixed {\n  kind: class\n  include: core@libcore, app@main::*\n}\n");
  const auto ir = diagram("mixed");
  EXPECT_NE(node(ir, "app@main::Cli"), nullptr);
  EXPECT_EQ(node(ir, "core@libcore::memory"), nullptr);
}

TEST_F(TestDeploymentView, ADeploymentDiagramLeavesOutWhatIsNoDeployment) {
  load(std::string(kCore) + "diagram mixed {\n  kind: deployment\n  include: core@libcore, app@main::*\n}\n");
  const auto ir = diagram("mixed");
  EXPECT_NE(node(ir, "core@libcore::memory"), nullptr);
  EXPECT_EQ(node(ir, "app@main::Cli"), nullptr);
}

TEST_F(TestDeploymentView, ADeploymentDiagramOfNoDeploymentSaysSo) {
  load(std::string(kCore) + "diagram none {\n  kind: deployment\n  include: app@main\n}\n");
  const auto ir = diagram("none");
  EXPECT_TRUE(ir["nodes"].empty());
  EXPECT_NE(ir.value("notice", "").find("No deployment selected"), std::string::npos) << ir.dump();
}

TEST_F(TestDeploymentView, ARelationBetweenCopiesNoRuleChoosesIsNotDrawn) {
  // two deployments each hold both ends, neither of them in its home: §2.1 as written chooses none (DS-950 Q7; the
  // one-visual-option question, §7.7, is still open)
  load(
      "package core {\n"
      "  module a {\n    class A {\n      - refs b_: core@b::B\n    }\n  }\n"
      "  module b {\n    class B { }\n  }\n"
      "}\n"
      "package app {\n"
      "  deployment one {\n    kind: library\n    @contains core@a\n    @contains core@b\n  }\n"
      "  deployment two {\n    kind: library\n    @contains core@a\n    @contains core@b\n  }\n"
      "}\n"
      "diagram both {\n  kind: deployment\n  include: app@one, app@two\n}\n");
  EXPECT_TRUE(edges(diagram("both")).empty());
}

TEST_F(TestDeploymentView, TwoCapturedModulesOfOneNameAreTwoCopies) {
  // libdriftspec captures ds::render and, through drift::core::*, core's render: two boxes of one name, two copies (review of !723)
  load(
      "package core {\n"
      "  module top {\n"
      "    module render { }\n"
      "    module scene { }\n"
      "  }\n"
      "}\n"
      "package ds {\n"
      "  module render { }\n"
      "  deployment lib {\n"
      "    kind: library\n"
      "    @contains ds@render\n"
      "    @contains core@top::*\n"
      "  }\n"
      "}\n"
      "diagram shipped {\n  kind: deployment\n  include: ds@lib\n}\n");
  const auto ir = diagram("shipped");
  std::set<std::string> ids;
  for (const auto& n : ir["nodes"]) EXPECT_TRUE(ids.insert(n["id"].get<std::string>()).second) << "drawn twice: " << n["id"];
  const auto* ds = node(ir, "ds@lib::ds@render");
  const auto* core = node(ir, "ds@lib::core@top::render");
  ASSERT_NE(ds, nullptr);
  ASSERT_NE(core, nullptr);
  EXPECT_EQ((*ds)["refs"]["home"], "ds@render");
  EXPECT_EQ((*core)["refs"]["home"], "core@top::render");
  EXPECT_NE(node(ir, "ds@lib::scene"), nullptr);  // a name it holds once keeps its short path
}

}  // namespace
